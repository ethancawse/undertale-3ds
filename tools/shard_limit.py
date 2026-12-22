"""The one bound a host test puts on a wait for a local child (a process, a file it writes) that ends on its own.

Such a wait ends on its event; its limit only names a hang. A fixed few seconds failed under a full host suite's load
(test_azremote's fake SSH probe, test_buildshare's release.ready). hostsuite gives each shard its time limit as
HOSTSUITE_SHARD_LIMIT_S; a wait takes half of it, so a hang names itself before the suite kills the shard. Run alone,
the shard limit is hostsuite's JOB_TIMEOUT. A limit that is itself the behaviour under test (a launcher's timeout, a
deadline a test asserts) is not a hang bound and stays as it is.

    from shard_limit import hang_limit
    subprocess.run(argv, timeout=hang_limit())
"""
import os

ENV = 'HOSTSUITE_SHARD_LIMIT_S'
JOB_TIMEOUT = 1800  # hostsuite.JOB_TIMEOUT (test_hostsuite pins the two equal)


def hang_limit():
    return float(os.environ.get(ENV) or JOB_TIMEOUT) / 2
