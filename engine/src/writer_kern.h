#pragma once
// The base writer's kerning, as its Draw event steps it: for each table, a letter, then its step + 8. Papyrus's (the
// writer's global typer 18) moves the letter's place before it is drawn; fonts 8 and 9 move it after its spacing.
// The composer's caption layout reads these (engine/src/compose/compose_port_probes.c). The Old writer front
// (platform/3ds/source/z_writerfront.c) keeps its own copy: that file's bytes are pinned by the native compile
// launcher (tools/buildcache/mexdlg_native_compile.py, writer_route), so it cannot include this header. The two must
// stay the same bytes: tools/analysis/m0rec/test_caption_probes.py compares them.
#define WRITER_KERN_PAP "l\x0Ai\x0AI\x0A!\x0A.\x0AS\x09?\x0A" "D\x09" "A\x09'\x09"
#define WRITER_KERN_8 "w\x0Am\x0Ai\x06l\x06s\x07j\x07"
#define WRITER_KERN_9 "D\x09Q\x0BM\x09L\x07K\x07" "C\x09.\x05!\x05O\x0AW\x0AI\x02T\x07P\x06R\x06" "A\x09H\x09" "B\x09G\x09" "F\x07?\x05'\x02J\x07"
