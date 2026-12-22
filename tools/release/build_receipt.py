"""The build receipt is written by platform/3ds/build.sh beside each package when
CTRPORT_BUILD_RECEIPT=1 and checked when validating the package. It uses only the standard library, so
a release source archive can carry the writer without the validator's imports.

  py -3 tools/release/build_receipt.py FILE --build-dir D --aot A (--tree T | --source C) --words W [--package P]

It writes FILE.receipt.json: {"sha256": the package's bytes, "source": the commit, "clean": whether the tree had no
tracked changes, "words": the build's words joined with "+", "inputs": {name: sha256} for every file of D/generated,
D/romfs and the AOT folder (as generated/..., romfs/..., aot/...), and with --package (a drawcheck twin) the package it
mirrors, such as "steam/old"}. Written right after the build links, because the AOT folder is shared by every build of
a model and a later build would change it. --tree must name the root of its own Git checkout. With --source, clean
is false. A build with a battle music plan also includes its data digest, planned group count, and refusal list.
Any failure exits non-zero, and build.sh then stops (a requested receipt is never skipped silently).
"""
import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def tree_digests(root, prefix):
    """{prefix/relative path: sha256} of every file under root; root must be a folder."""
    root = Path(root)
    if not root.is_dir():
        raise SystemExit(f'build_receipt: {root} is not a folder')
    return {f'{prefix}/{q.relative_to(root).as_posix()}': sha256(q) for q in sorted(root.rglob('*')) if q.is_file()}


def receipt(file, build_dir, aot, words, tree=None, source=None, package=None):
    """The receipt of one package, as a dict (see the module doc)."""
    if bool(tree) == bool(source):
        raise SystemExit('build_receipt: give --tree (a git checkout) or --source (a commit; the tree then counts as '
                         'not clean)')
    if tree:
        git = ['git', '-C', str(tree)]
        def git_call(*args, check=True):
            # A loaded Windows machine can take minutes to refresh the worktree's index.
            # Keep the same clean-tree checks, but report an actual timeout separately.
            try:
                return subprocess.run(git + list(args), capture_output=True, text=True, check=check,
                                      stdin=subprocess.DEVNULL, timeout=300)
            except subprocess.TimeoutExpired as exc:
                raise SystemExit(f'build_receipt: git {" ".join(args)} timed out after {exc.timeout}s: {tree}') from exc

        # At its root, a work tree's --show-cdup is empty (a subfolder prints ../): no path text is compared, so msys2
        # git and Git for Windows, which spell drive paths differently, agree.
        root = git_call('rev-parse', '--show-cdup', check=False)
        if root.returncode or root.stdout.strip():
            raise SystemExit(f'build_receipt: --tree must name its own Git root: {tree}')
        src = git_call('rev-parse', 'HEAD').stdout.strip()
        dirty = git_call('status', '--porcelain', '--untracked-files=no').stdout.strip()
        clean = not dirty
    else:
        src, clean = source, False
    inputs = {}
    for sub in ('generated', 'romfs'):
        inputs.update(tree_digests(Path(build_dir) / sub, sub))
    inputs.update(tree_digests(aot, 'aot'))
    r = {'sha256': sha256(file), 'source': src, 'clean': clean, 'words': words, 'inputs': inputs}
    if package:
        r['package'] = package
    return r


def main(argv=None):
    ap = argparse.ArgumentParser(prog='build_receipt.py', description=__doc__.split('\n')[0])
    ap.add_argument('file')
    ap.add_argument('--build-dir', required=True)
    ap.add_argument('--aot', required=True)
    ap.add_argument('--tree')
    ap.add_argument('--source')
    ap.add_argument('--words', required=True)
    ap.add_argument('--package')
    ap.add_argument('--battle-music')
    a = ap.parse_args(argv)
    r = receipt(a.file, a.build_dir, a.aot, a.words, a.tree, a.source, a.package)
    if a.battle_music:
        with open(a.battle_music, encoding='utf-8') as music:
            r['battle_music'] = json.load(music)
    Path(a.file + '.receipt.json').write_text(json.dumps(r, indent=1, sort_keys=True), encoding='utf-8')
    print(f'receipt {a.file}.receipt.json: {r["source"]} clean={r["clean"]} words={a.words} inputs={len(r["inputs"])}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
