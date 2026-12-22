#!/usr/bin/env bash
# Build the 3DS frontend: the .3dsx, and the .cia when makerom and bannertool are installed.
#
# usage: platform/3ds/build.sh [undertale|deltarune] [n3ds|o3ds] [Release|RelWithDebInfo|Debug|MinSizeRel] [profile] [heap]
#                              [aot|aot=chapters|aot=single|aot=off|aot=<dir>] [data=<game folder>] [aot-stress] [memcap=<KB>]
#                              [openh264=off] [reachgate] [shots] [roomplan=off] [roomplan-rec] [smalltext|smalltext=off] [publish|publish-twin]
#                              [cia80] (DR Old installed CIA only, +8 MiB linear; separate directory)
#                              [slotdiag] (per-room dynamic-slot/heap counters, separate build directory)
#                              [recordfail=<n>] (force surface-record growth failure after n ops; diagnostic build directory)
#                              [gameend] (a test may end in game_end and the game closes, which the exit path's
#                              check needs; separate build directory, never a release)
#                              [statedump=<frame>] (state hash: dump every variable's hash at that frame, separate build directory)
#                              [audiocap] (records the DSP mix and channel events to the SD card, separate build directory)
#                              [pcmhash] (logs a hash of every stream's PCM, to compare builds; separate build directory)
#                              [loadaudio-control] (UT pcmhash only: matched observer, spare first-buffer preparation disabled)
#                              [audiometrics] (decoder allocation bytes and ticks per frame; Release diagnostic directory)
#                              [adpcmprobe] (UT native DSP block/reference check before audio startup; diagnostic only)
#                              [adpcmsfx] (compressed SFX cache/PCM feeder prototype; separate directory)
#                              [adpcmmusic] (native music adapter prototype; separate directory)
#                              [adpcmtestmtime] (TEST ONLY, requires adpcmmusic; emulator unknown-mtime gate)
#                              [adpcmpack|adpcmpack=off] (UT mono sound effects as DSP-ADPCM from the builder's
#                              adpcm-sfx.dtsp; default in UNDERTALE Old builds)
#                              [adpcmfault=tail|seam|pool|ring] (TEST ONLY, needs the pack: that linear allocation
#                              of the sound feeder or the pack fails; separate directory)
#                              [audio-convert] (private DSP-ADPCM objects and SD indexes; runtime adapter selection pending)
#                              [surfcensus] (logs how every game surface is made, bound and drawn out; separate build directory)
#                              [scissorcensus] (logs each empty scissor z_scissorwrap.c repairs, at the 1st, 2nd, 4th, ...;
#                              test only, separate build directory, never a release)
#                              [stackpeak] (UNDERTALE Old: logs each thread's stack high-water mark at each room load and
#                              at the thread's end, full stack sizes, source/z_memreclaim.c; test only, never a release)
#                              [textfit] (UNDERTALE: logs the other-screen text fit and the dialogue draws left on the game
#                              screen, diag/ctr_textfit.inc; separate build directory, never a release)
#                              [vramcensus] (per-bank VRAM free and largest gap at the bench's own samples, diag/
#                              ctr_vram_census.c; separate build directory, never a release)
#                              [offdraw] (instance census and offdraw.txt kill/hash-skip experiments; separate build directory)
#                              [halfcensus] (logs the largest scale each texture item is drawn at in one room; test only,
#                              separate build directory)
#                              [pklindiag] (UNDERTALE o3ds: logs a linear free-block census and the linear copies' accounting at
#                              each room load; test only, separate build directory)
#                              [pklinstress] (UNDERTALE o3ds: promotion reads into linear memory wait 250 ms each piece and
#                              every room load stops them; test only, separate build directory)
#                              [halfart|halfart=box|point|balanced[N]] (UNDERTALE o3ds only: the art tools/analysis/halfart/
#                              undertale.txt lists (Omega Flowey) stored at half resolution, box-filtered ("halfart" = box,
#                              the fallback if the full set can't fit); point: no filter (test); balanced[N]: box, only the
#                              frames undertale-balanced[N].txt lists (comparison); separate build directory, own SD cache folder)
#                              [natsurf6wide] (native-scale surfaces with lossy draw classes too; candidate, separate build directory)
#                              [knightnew-history|knightnew-history=off] (Knight GPU: trims the Knight afterimage spill
#                              copies' unused columns; ON by default in DELTARUNE New, a no-op in other builds; "=off" builds
#                              without it in its own build directory)
#                              [gpukick=off|gpukick|gpukick=multi|gpukick=multi-force] (DELTARUNE New, pacer: hand
#                              the GPU the commands recorded so far while the frame still records. Default multi with
#                              a gate: only after 3 frames in a row whose main + GPU passed the slot while each
#                              fit it; off = the control without it; gpukick (single prefix) is gone; multi-force =
#                              every frame, Azahar identity diagnostic only; a no-op in other builds)
#                              [gpukick-trace] (DELTARUNE New: the per-frame KT trace between bench windows,
#                              for console builds; off by default and in release)
#                              [knightgpu-texenv=off] (knightgpu, cheaper blend and fog switches: ON in DELTARUNE
#                              New, a no-op elsewhere; "=off" builds without it in its own build directory, the forced-off
#                              control)
#                              [knightgpu-compact=off|force] (knightgpu, VRAM compaction for hot spilled surfaces: ON in
#                              DELTARUNE New, a no-op elsewhere; "=off" builds without it and "=force" the forced control
#                              (moves every few frames; tests only), each in its own build directory)
#                              [knightgpu-dspe=on|scalar|off] (knightgpu dspe, typed regions' draw_surface_part_ext with
#                              real arguments and a draw session: ON in DELTARUNE New, OFF elsewhere ("=on" and "=scalar"
#                              are for DELTARUNE New only; "=scalar" without the session); "=off" and "=scalar" share the
#                              ON build's directories)
#                              [plain-s] (UNDERTALE: the plain speed link, its only link; every UNDERTALE build is a
#                              Release configuration linked plain-S, with or without the word)
#                              [dr-safety] (DELTARUNE Old Release with source URL: build without the hot-address pad
#                              while layout checks are paused; separate build directory)
#                              [inputperiod=<0|8|16>] [inputstall=<ms>] (input sampler diagnostics; separate build directory)
#                              [spikerec] (playtest spike recorder: every frame that misses its slot, written to
#                              spikes.txt at room changes; source/z_spikerec.c; separate build directory, never a release)
#                              [fallscan] (fallback and thread census for test/play builds; separate build directory)
#                              [paneltrace] (UNDERTALE drawpath lab only: both LCDs' submitted and selected pages)
#                              [fightgal] (UNDERTALE gallery on playtest's camera recipe, `m0b drawpath play playtest
#                              twocam` (lever1 on Old by default); source/z_fightgal.c; separate build directory, never a release)
#                              [freewins] (main-loop segment timers and off switches; source/z_freewins.c;
#                              separate build directory, never a release)
#                              [bfprobe] (main-thread waits in a sweep, [bfprobe] log lines; ctr_benchmark.c's end;
#                              separate build directory, never a release)
#                              [dimlightdiag] (UT sandboxed Options/FPS/late faults and optical markers;
#                              separate build directory, never a release)
#                              [arenalog] (UNDERTALE o3ds: the audio arena with peak, fallback and heap-lock census lines;
#                              separate build directory, never a release)
#                              [asgprobe] (UNDERTALE test only: ARM11 counters and per-frame drawSprite ticks, source/ctr_asgprobe.c;
#                              asgframes.txt / asgtime.txt / asgdump.txt in the game folder; separate build directory, never a release)
#                              [utashadow] (UNDERTALE lab only: compare each Smart-fine draw plan with the full path)
#                              [frametrace] (every frame of a bench window: phases, pacer, GPU waits, SD calls, decodes,
#                              tile loads, written to frametrace.txt after the window; source/z_frametrace.c;
#                              separate build directory, never a release)
#                              [flowdiag] (UNDERTALE: every draw-time tile load and floor guard decision with free
#                              linear and heap memory and plan membership; source/z_flowdiag.c;
#                              separate build directory, never a release)
#                              [titandiag] (per-frame Step/Draw/other split and the costliest events of slow bench frames,
#                              in log.txt as [td] lines; source/z_titandiag.c; separate build directory, never a release)
#                              [exittrail] (the exit's steps after the last log line, each in labboot.txt with its thread;
#                              source/z_exittrail.c; o2DS kernel panic diagnosis, separate build directory, never a release)
#                              [ballast] (UNDERTALE: --ini ballast_* keys hold the second-screen features' heap, linear,
#                              CPU and GPU budget; source/z_ballast.c; separate build directory, test builds
#                              only, never a release)
#                              [savefail] (UNDERTALE: --ini savefail_at=F[,G] shows a test warning at frame F (and G)
#                              without failing a save. --ini savefail_ack=K dismisses only test warnings after K frames.
#                              source/z_savewarn.c; separate build directory, test builds only, never a release, not with ballast)
#                              [stalecarry] (UNDERTALE: the screen-move line's carry fields and the death flash watch,
#                              battle_probe 32; source/z_stalecarry.c; separate build directory, diagnostic builds only,
#                              never a release)
#                              [substrcursorstats] (UNDERTALE: snapshot hit, miss and over-cap counts, separate
#                              diagnostic build directory)
#                              [nowriterfront|writerfront-fallback|writerfront-count] (UNDERTALE Old: the dialogue writer's
#                              native front off, every Draw through its fallback, or front/fallback counts in the log;
#                              source/z_writerfront.c; separate build directories, test builds only)
#                              [stripfront|stripfront-fallback|stripfront-count|nostripfront] (UNDERTALE Old, writerfront
#                              builds: Asriel's strips Draw in native code, every Draw through its fallback after the
#                              checks, or the fall details in the log; source/z_stripfront.c; separate build directories).
#                              ON by default with drawpath (backend 2's lab and playtest builds);
#                              nostripfront is their control arm
#                              [noasgstep|asgstep-fallback|asgstep-mutant] (UNDERTALE: Asgore's fire bullets' Step
#                              fast path off, every bullet through the stock event, or the hash check's deliberate
#                              mutant; engine/src/z_asgstep.c; separate build directories, test builds only)
#                              [nog95burst] (UNDERTALE Old camera play builds: the G95 Draw's bullet births in the
#                              interpreter, the stock control arm; engine/src/z_g95burst.inc; separate build
#                              directory, test builds only)
#                              [hgskip] (LAB ONLY, UNDERTALE Old stripfront + drawpath builds: Hyper Goner's strips
#                              under the proven black cover are not drawn when the ini asks, compose_m0b_hgskip = 1;
#                              diag/ctr_hgskip.inc; separate build directory)
#                              [hgskipdiag] (hgskip with the lab's measurement: compose_m0b_hgskip = 2 counts only,
#                              the counts' report, the late/mixed checks, compose_m0b_hgskip_lab's trace, why diag
#                              and mutants; separate build directory)
#                              [towerprof] (tower draws' CPU per frame as [tprof] lines; source/vine_new_retain.inc;
#                              test builds only)
#                              [towerforce1|towerforce2] (tower strips without coverage, and with every cut 7d draw
#                              refused as well; same pictures; test builds only)
#                              [nol2] [ppforce] (DELTARUNE New: the phase plan's L2 off (the control), and the plan's
#                              eviction forced, with L2's counts as "Phase plan L2:" lines; source/z_phaseplan.c;
#                              separate build directories, test builds only)
#                              [typed|typed=off|typed=all|typed=<list>] [typed-stats] [typed-stress=<n>]
#                              [late-numeric=<entry>|late-numeric=off] (UNDERTALE lava copy on by default)
#
# Arguments may come in any order; the defaults are undertale, n3ds and Release. Output goes to
# build/3ds-<game>-<target>/: <game>-3ds-<target>.3dsx and <game>-3ds-<target>.cia. CTRPORT_RELEASE_SOURCE_URL
# adds -release to the selected directory name unless the recipe already uses -publish.
# "reachgate" compiles in the reach-mode identity gate, configured by the words in the game
# folder's statehash.txt, and builds into build/3ds-<game>-<target>-reachgate/; never a Release build.
# "shots" keeps the player's L+SELECT screenshot combo for debug and development (release builds have it off),
# and builds into build/3ds-<game>-<target>-shots/. Test screenshots (--autoshot, bench shots) work in
# every build.
# "publish" is the published prebuilt download's build (UNDERTALE only, with CTRPORT_RELEASE_SOURCE_URL, which CMake
# requires): the release composer, play table and two cameras (m0b drawpath play twocam, plus lever1 on Old; the one
# block after the argument loop sets them), linked plain-S (plain-s), with the same code as publish-twin. The two RomFS
# bench catalogs are empty because the scene scripts are private and the source archive must rebuild the download's
# RomFS.
# It builds into build/3ds-<game>-<target>-publish/, so the lab twin (the same recipe without publish) stays beside it.
# For a release source ZIP, use the words and URL in generated/<store>-<model>/rebuild.json with rebuild=<store>-<model>.
# "storepackboot" is an Old UNDERTALE lab-only build with a verified RomFS sound pack and isolated startup state.
# "rosaprobe" logs each pause and backlight switch of the Rosalina watcher (source/ctr_rosalina.c), for hardware
# test kits, and builds into build/3ds-<game>-<target>-rosaprobe/.
# "rosalow=arm" and "rosalow=script" (UNDERTALE Old, tests only; source/z_rosalow.c): the combo lowering's arm byte, which
# tools/analysis/rosalow_arm.py sets in a copy of the .3dsx, and its Azahar script. They build into
# build/3ds-<game>-<target>-rosalow<word>/.
# "utfadeprobe" (UNDERTALE, tests only) writes the game screen's picture during each room change's load to the game
# folder (source/z_utfade.c), and builds into build/3ds-<game>-<target>-utfadeprobe/; never a Release build.
# "roomstall" (UNDERTALE, tests only) times each room payload read and the log file's writes,
# with two run-time switches (--ini roomstall_cache=N, --ini roomstall_flush=S; source/z_roomstall.c), and builds into
# build/3ds-<game>-<target>-roomstall/; never a Release build.
# "bootfast" (UNDERTALE, tests only) puts the boot-time levers behind one run-time switch
# (--ini bootfast=MASK; source/z_bootfast.c), and builds into build/3ds-<game>-<target>-bootfast/; never a Release build.
# "bsplace" (UNDERTALE, tests only): L switches the split battle's preset A between the box centred with the whole
# bottom (b) and the box centred with the HP line and buttons left at the bottom (c) (source/z_battlesplit.c), and
# builds into build/3ds-<game>-<target>-bsplace/; never a Release build.
# "drawbase" (UNDERTALE, measurement only): add the legacy Split entries and enable bsplace.
# "drawbasepmu" (UNDERTALE Old, measurement only): per-frame Step, Draw, present, GPU and scanout with drawbase.
# "stepbench" (Old UNDERTALE with drawbasepmu): --ini step_exact=0 or 1 and a Step span for turn 12.
# The composer pack continues to use the stock spec, and the build and legacy table have separate output paths.
# "benchentry" (UNDERTALE m0b, measurement only): the composer's pack also takes the bench's battle entries
# (tools/layout/compose-lab/undertale-entrybench.json: the rooms where the bench makes the battler, which the game's own
# code never does); a release pack never has them.
# "benchadopt" (Old UNDERTALE, measurement only, never a release): the room bench's [bench-adopt/v1] lines, each
# counted LCD adoption and each visit's flip snapshot, logged at exit; check_release --binary
# refuses a binary holding the tag.
# "m0b" (UNDERTALE): the composer beside the split battle's route (the M0b adapter, diag/ctr_m0b.inc), and
# its pack made from the scene specs for the player's data (romfs:/layout/undertale.cpk). The build draws as before
# until a run asks: --ini compose_m0b=1 compares the two, =2 draws the composer's answer where it is the route's place;
# =3 and =4 are timing arms whose pictures are no evidence (the modes are listed in the adapter's head). Builds into
# build/3ds-<game>-<target>-m0b/. With CTRPORT_RELEASE_SOURCE_URL it builds in
# release form: the adapter's log lines are numbered and carry no text (diag/ctr_t1_log.h; tools/compose/t1_codes.py
# decodes a log). "m0bdual" (a test build, never a release) is m0b with the VM's event marker kept as well and every
# read of a draw's site compared with it (engine/src/z_composeevent.h): the check of the rule that reads the site
# with nothing in the VM. Builds into build/3ds-<game>-<target>-m0b-dual/.
# "drawpath" (UNDERTALE): m0b plus the draw path, the place-a-piece interface's backend 2
# (source/ctr_drawpath.inc at ctr_renderer.c's end), which draws every composed piece where the composer places it.
# The build draws as before until a run asks: --ini compose_m0b=9 --ini compose_m0b_backend=2. Builds into
# build/3ds-<game>-<target>-m0b-drawpath/. A release may give it.
# "rend2timing" uses the Old release renderer adapters in the UNDERTALE Old drawpath/frametrace lab directory.
# "lever1" (UNDERTALE Old, with drawpath; a release may give it): turned
# fine runs and the stars (diag/ctr_lever1.inc and ctr_lever1_stars.inc at ctr_renderer.c's end, CMake's
# CTRPORT_LEVER1). The draw path's UNDERTALE Old lab builds carry it by default, as they
# carry the strips front; "nolever1" is the control. Armed with no compose_m0b_fastrow line; a fastrow line arms it
# with bit 1048576 (the stars with 2097152 too) and disarms it without. Builds into build/3ds-<game>-o3ds-m0b-drawpath-lever1[...]/.
# "flushcut" (lab only, never a release): one binary for the whole-heap flush A/B. --ini flushcut=N
# (diag/ctr_flushcut.c): bit 0 flushes each command list by range and drops C3D_FrameEnd's whole-heap flush, bit 1
# skips the frame-end LCD register read, N / 256 sets the core-1 time limit; GSP calls are timed either way. A console
# row carries the arm in compose_m0b_fastrow (bit 536870912 = 3, bit 1073741824 = limit 30%). With flushcut=0 (or no
# key) the build draws and flushes as without the word. UNDERTALE with drawpath (lever1 too). Builds into [...]-flushcut/.
# "listflush" (release form of flushcut's bit 0, off by default pending hardware verification): each GPU command
# list flushed by range, C3D_FrameEnd's whole-heap flush gone (CMake's CTRPORT_LISTFLUSH). Not
# with flushcut, nor with DELTARUNE New's GPU kick. Builds into [...]-listflush/.
# presentpub is no word: every drawpath build has it (CMake's CTRPORT_DRAWPATH; the
# composed route's bottom in libctru's spare page, source/ctr_presentpub.h). The word `presentpub` is refused with that
# note; presentpub = 0 (an --ini or settings.ini line) keeps the stock single page in the same package.
# "twocam" (UNDERTALE; the two-camera Split): drawpath plus the composed frame drawn through its
# camera set. In a lab build only when an --ini or settings.ini line says compose_twocam = 1 (the same binary without
# it draws as drawpath: the A/B); builds into build/3ds-<game>-<target>-m0b-drawpath-twocam/. In release form (with
# CTRPORT_RELEASE_SOURCE_URL, and always in publish and publish-twin) the cameras are on as built and read no
# compose_twocam line (diag/ctr_m0b.inc, CTRPORT_M0B_T1).
# "playtest" (with m0b; tests only) adds the declared Split play changes (engine/src/play/play_change.c) and their
# table for the player's data (aot_play.c: tools/aot/prepare.py --compose, tools/aot/playchange.py), and the adapter
# asks the engine before each Step for the play the fight's composed interval was admitted with (diag/ctr_m0b.inc,
# m0bPlayStep): a scene made for a play change composes in compose_m0b = 9, and only then do its Steps run it. "playtest=<folder>" takes the compose declarations from that
# folder for both the pack and the table (a declaration not yet in tools/layout/compose). Needs aot. Builds into
# build/3ds-<game>-<target>-m0b-play/; never a release.
# "play" (with m0b drawpath) builds the play table and admission without the controls of "playtest". "play=<folder>"
# uses that folder for both the composer pack and the table. Builds into build/3ds-<game>-<target>-m0b-drawpath-playtable/.
# The measured Old composer witnesses need another 7,940 B of late RX on Steam and 4,900 B on GOG in the current layout.
# "drawcheck" (UNDERTALE, tests only): every GPU command list is recorded for the draw check
# (diag/ctr_drawcheck.c; drawcheck.txt in the game folder names the frames; tools/drawcheck/ reads drawcheck.bin).
# Nothing drawn changes. Goes with any other word (m0b, drawpath); builds into build/3ds-<game>-<target>[...]-drawcheck/.
# Its scene table is the shipping one (undertale-scenes.json carries groups 69-75 and 94).
# "labcrash" (UNDERTALE, tests only): labguard's own fault injection, --labguard-crash=<kind> and
# --lab-crash stall-<step> (source/z_labguard.c's LG_CRASHTEST), for labguard's console tests; the plain dev build has
# neither. Builds into build/3ds-<game>-<target>-labcrash/; never a Release build (no labguard there).
# "bubblecheck" (UNDERTALE, with smalltext) logs every Crisp line, any font, that comes closer to its bubble's or the
# battle box's right edge than PC's ink allows, leaves the screen where PC's stays on it, or comes closer to the line
# below it than PC's (source/z_smalltext.c; tools/analysis/bubblecheck_report.py makes the table), for tours and
# benches, and builds into build/3ds-<game>-<target>-bubblecheck/; never a Release build.
# "touchtest" (UNDERTALE, tests only; source/z_battletouch.c): touchscript.txt in the game folder drives the stylus in
# battles ("<frame> pen <x> <y>" / "<frame> up", frames from the battle's first), even during a test, and each stylus
# frame goes to the log as a [touch] line; builds into build/3ds-<game>-<target>-touchtest/; never a Release build.
# "touchqueue" enables touchtest with packaged RomFS scene/tape reads, for self-contained shared-queue rows.
# "nametrace" opts naming campaigns into per-frame naming records; general touchtest/queue builds omit them.
# The room plan (tools/roomplan/build_plan.py): each room's first tiles, from the committed records resolved against the
# game data, go into the RomFS (romfs:/roomplan/undertale.dtp; DELTARUNE: <chapter folder>.dtp for each chapter with a
# record). Without game data or a record for it the build goes on without one. "roomplan=off" builds without it into build/3ds-<game>-<target>-noplan/.
# "roomplan-rec" compiles in the room plan recorder (n3ds only; roomplan-rec.txt in the game folder) and builds into
# build/3ds-<game>-<target>-rprec/; never a release build.
# "profile" compiles in the GML script profiler and builds into build/3ds-<game>-<target>-profile/;
# put an empty profile.txt in the game folder to turn it on. It also logs the renderer's own CPU time
# ([render] lines in log.txt).
# "heap" compiles in the heap profiler (source/ctr_heap_profile.c) and builds into build/3ds-<game>-<target>-heap/;
# the log then lists the call stacks holding the most heap at each [mem] line and every 30 s.
# "memcap=<KB>" splits only that much memory between the heap and linear memory, the way a console that grants that
# much would, for testing in an emulator that grants more (Azahar gives an Old 3DS .3dsx 89 MB). It caps what is left
# after the load image: on an Old 3DS that is 65528 KB less the image (tools/analysis/console_memcap.py prints it for a
# build); Azahar's New 3DS grant already matches the console's. It builds into build/3ds-<game>-<target>[-heap]-cap<KB>/.
# "aot" compiles the game's hottest GML code to C from the committed lists in tools/aot/selection/ and
# your own game files, 4 MB of code for o3ds and 12 MB for n3ds, and the build goes into the usual folder. It needs
# Python 3 and the game folder: data=<folder>, $CTRPORT_UNDERTALE_DATA / $CTRPORT_DELTARUNE_DATA, or the game's
# folder in a Steam library. Missing game data warns and builds without AOT. Missing Python is a fatal error.
# CTRPORT_PYTHON can name the builder's interpreter explicitly, surviving the login shell's PATH reset.
# "aot=off" builds without it, quietly. "aot" is the default for both games on both targets.
# UNDERTALE still needs recognized player data with aot=off: its battle-grid geometry is derived privately at build time.
# For DELTARUNE "aot" means "aot=chapters": each chapter gets the whole budget. tools/aot/prepare.py --chapters
# generates one set per chapter into build/aot-deltarune-<target>-chapters/ from tools/aot/selection/deltarune-parts.txt,
# each is linked into a module of its own in the romfs, and a chapter's module is loaded when the chapter starts.
# For UNDERTALE it means "aot=single": prepare.py generates one set into build/aot-<game>-<target>/ from
# tools/aot/selection/<game>.txt, linked into the program. "aot=single" also builds DELTARUNE that way (one budget for
# the whole game), into build/3ds-deltarune-<target>-single/.
# "aot=<dir>" compiles in code tools/aot/gmlaot.py generated into <dir> and builds into build/3ds-<game>-<target>-aot/.
# "aot-stress" also makes that code hand over to the interpreter every few blocks, a test of the fallback, and builds
# into build/3ds-<game>-<target>-aot-stress/.
# Typed regions (tools/aot/typed.py) are on by default wherever "aot" generates the code. For
# DELTARUNE ("typed=all") typed.py makes them in every code entry the AOT compiles, wherever its rules accept a region,
# from the player's data. For UNDERTALE the loops of the code entries listed in tools/aot/selection/typed-undertale.txt
# run as typed C code, or those of typed-undertale-<target>.txt where that file exists (UNDERTALE Old: the credits
# bullets' Draw, creddodge lever 2). "typed=<list>" takes any other list. "typed=off" builds without them, generating into
# build/aot-<game>-<target>[-chapters]-tyoff/ inside its CMake tree. With
# "aot=<dir>" they are off unless "typed" is given (the directory then needs prepare.py --typed's aot_typed.c), and that
# build goes into -aot-ty/. "typed-stats" also counts each region's entries, guard failures, hand-overs and exits for
# the log (-tystats); "typed-stress=<n>" fails one region entry in n and hands over at one block in n (-tystress<n>).
#
# The software video decoder, openh264, is built first by tools/deps/openh264/build.sh into build/deps/openh264/: the
# first time it downloads the pinned release (cached in build/deps/cache/), afterwards it does nothing. If that fails
# (no network the first time, say) the build goes on without it and warns: the videos then have no pictures where
# there's no hardware decoder. "openh264=off" builds without it, quietly. UNDERTALE, which has no videos, never has it.
#
# Needs devkitPro with the 3ds-dev group, plus makerom and bannertool for the .cia.
# 3ds-libvorbisidec and 3ds-libogg are optional: music is decoded with Tremor when they are installed and
# with the slower stb_vorbis otherwise.
# On Windows, run it from the devkitPro MSYS2 shell, or from any shell as:
#   C:/devkitPro/msys2/usr/bin/bash.exe --login -c "cd <repo> && platform/3ds/build.sh"
set -euo pipefail
shopt -s inherit_errexit

flowcode=OFF
flowcode_plan=
game=undertale
target=n3ds
config=Release
profile=OFF
heap=OFF
slotdiag=OFF
gameend=OFF
statedump=
audiocap=OFF
pcmhash=OFF
loadaudio_control=OFF # loadaudio-control requires UT pcmhash; matched observer without spare first-buffer preparation
audiometrics=OFF
adpcmprobe=OFF
adpcmsfx=OFF
adpcmmusic=OFF
adpcmtestmtime=OFF
adpcmpack=     # ON, OFF, or empty: the default (ON in UNDERTALE Old, OFF elsewhere)
adpcmfault=0   # TEST ONLY: 1 tail, 2 seam, 3 pool, 4 ring (the allocation that fails)
audio_convert=OFF
surfcensus=OFF
scissorcensus=OFF
stackpeak=OFF
textfit=OFF
vramcensus=OFF
offdraw=OFF
halfcensus=OFF
m0b=OFF
m0rec=OFF    # m0rec: a logical recorder in the m0b lab build
m0bdual=OFF
drawpath=OFF
rend2timing=OFF
lever1=OFF   # lever1: turned fine runs and the stars (CTRPORT_LEVER1), with drawpath (its default there)
lever1_word= # a lever1 word was given (nolever1 too): no draw path default
flushcut=OFF # flushcut: the whole-heap flush A/B and GSP timing (CTRPORT_FLUSHCUT), lab only
listflush=OFF # listflush: per-list flush instead of the whole-heap flush (CTRPORT_LISTFLUSH), the product form
twocam=OFF
playtest=OFF
play=OFF
play_dir=   # compose declarations for both the pack and play table
shoptest=OFF    # title for the shop playtest package
drawcheck=OFF
pklindiag=OFF
pklinstress=OFF
halfart=        # point, box or balanced: the half-resolution art prototype
natsurf6wide=OFF
cia80=OFF
knightnew_history=   # ON, OFF, or empty: the default (ON in DELTARUNE New, no effect elsewhere)
gpu_kick=ON   # gpukick words: takes effect in DELTARUNE New only; gpu_kick_mode single, multi or multi-force
gpu_kick_mode=multi
gpu_kick_trace=OFF   # gpukick-trace: KM rev 5's per-frame trace (row builds)
knightgpu_texenv=ON
knightgpu_compact=ON
knightgpu_compact_force=OFF
sharebuf=ON        # sharebuf=off: no shared surface buffers (DELTARUNE New only)
sharebuf_test=OFF  # sharebuf=test: force one sharebuf violation (a test build)
sharebuf_fulltest=OFF # sharebuf=fulltest: every whole clear of a shared scratch fills it all, each cut checked (a test build)
sharebuf_g2=ON     # sharebuf=g1: sharebuf without G2 (the base of check_sharebuf_layout.py --g2)
knightgpu_dspe=   # SESSION, SCALAR, OFF, or empty: the default (SESSION in DELTARUNE New, OFF elsewhere)
smalltext=     # ON, OFF, or empty: the game's default (UNDERTALE and DELTARUNE New ON, DELTARUNE Old OFF)
aot_mode=      # off, auto (the "aot" argument) or a directory; empty: the game and target's default
data_dir=
aot_dir=
aot_stress=OFF
aot_skip=      # why an "aot" build went on without AOT
memcap=        # KB, empty: all the system grants
openh264=ON
typed_census=OFF
typed_framelog=OFF
spdcount=OFF  # spdcount (test word): per-frame [spd] counts of the speed/direction memo
typed=         # typed AOT regions: ON, OFF, or empty: ON where "aot" generates the code
typed_list=    # their selection list or "all"; empty: all for DELTARUNE, tools/aot/selection/typed-undertale.txt
typed_stats=OFF
typed_stress=
late_numeric_entry=auto # WAD16 numeric lava copy for generated single-table UNDERTALE
aot_region=
openh264_skip= # set when the openh264 build failed
reachgate=OFF
shots=OFF
publish=OFF
publish_twin=OFF
rebuild_arm=
storepackboot=OFF
rosaprobe=OFF
rosalow=
utfadeprobe=OFF
roomstall=OFF
bootfast=OFF
bsplace=OFF
drawbase=OFF
benchentry=OFF
benchadopt=OFF
drawbasepmu=OFF
stepbench=OFF
labcrash=OFF
bubblecheck=OFF
touchtest=OFF
touchqueue=OFF
nametrace=OFF
roomplan=ON
roomplan_rec=OFF
plain_s=OFF
dr_safety=OFF
input_period=16
input_stall=0
pacer_observe=OFF
pacer_rule=OFF
pacer_csv_diag=OFF
record_fail_after= # empty: no allocation injection
spikerec=OFF
fallscan=OFF
fightgal=OFF
paneltrace=OFF
freewins=OFF
uttc_mode=     # uttc (test words): empty, OFF (uttc=off) or FORCE (uttc-force)
dprank_mode=   # dprank (test words): empty, OFF (dprank=off: always the scan) or DIAG (dprank-diag)
bfprobe=OFF
dimlightdiag=OFF
arenalog=OFF
frametrace=OFF
asgprobe=OFF
utashadow=OFF
flowdiag=OFF
titandiag=OFF
exittrail=OFF
ballast=OFF
savefail=OFF
stalecarry=OFF
substrcursorstats=OFF
writerfront=ON
stripfront=OFF
stripfront_word= # a stripfront word was given (nostripfront too): no draw path default
asgstep=ON
g95burst=ON
hgskip=OFF
repack_test= # test builds: a folder of <data.win folder>/ repack files for the RomFS (ctr_repack.inc)
repack_plans=OFF # repackplans: with repacktest, the plans leave out the tiles repack remaps (measured option A)
towerprof=OFF
towerforce=0
ppl2=ON
ppforce=OFF
# The build's words as its receipt records them (CTRPORT_BUILD_RECEIPT, at the end): every argument but the game,
# the target, the configuration and the ones that name a folder (aot=, data=), in the order given, joined with "+".
receipt_words=()
for arg in "$@"; do
    case "$arg" in
        undertale|deltarune|n3ds|o3ds|Release|RelWithDebInfo|Debug|MinSizeRel|aot=*|data=*) ;;
        *) receipt_words+=("$arg") ;;
    esac
done
for arg in "$@"; do
    case "$arg" in
        undertale|deltarune) game=$arg ;;
        n3ds|o3ds) target=$arg ;;
        Release|RelWithDebInfo|Debug|MinSizeRel) config=$arg ;;
        profile) profile=ON ;;
        heap) heap=ON ;;
        slotdiag) slotdiag=ON ;;
        recordfail=*)
            record_fail_after=${arg#recordfail=}
            if [[ ! "$record_fail_after" =~ ^(0|[1-9][0-9]*)$ ]] || (( ${#record_fail_after} > 5 )) || (( record_fail_after > 32767 )); then
                echo "recordfail needs an operation count from 0 through 32767" >&2
                exit 2
            fi
            ;;
        gameend) gameend=ON ;;
        statedump=*) statedump="${arg#statedump=}" ;;
        audiocap) audiocap=ON ;;
        pcmhash) pcmhash=ON ;;
        loadaudio-control) loadaudio_control=ON ;;
        audiometrics) audiometrics=ON ;;
        adpcmprobe) adpcmprobe=ON ;;
        adpcmsfx) adpcmsfx=ON ;;
        adpcmmusic) adpcmmusic=ON ;;
        adpcmtestmtime) adpcmtestmtime=ON ;;
        adpcmpack) adpcmpack=ON ;;
        adpcmpack=off) adpcmpack=OFF ;;
        adpcmfault=tail) adpcmfault=1 ;;
        adpcmfault=seam) adpcmfault=2 ;;
        adpcmfault=pool) adpcmfault=3 ;;
        adpcmfault=ring) adpcmfault=4 ;;
        audio-convert) audio_convert=ON ;;
        surfcensus) surfcensus=ON ;;
        scissorcensus) scissorcensus=ON ;;
        stackpeak) stackpeak=ON ;;
        textfit) textfit=ON ;;
        vramcensus) vramcensus=ON ;;
        offdraw) offdraw=ON ;;
        halfcensus) halfcensus=ON ;;
        m0b) m0b=ON ;;
        m0rec) m0b=ON; m0rec=ON ;;
        m0bdual) m0b=ON; m0bdual=ON ;;
        drawpath) m0b=ON; drawpath=ON ;;
        rend2timing) rend2timing=ON ;;
        lever1) lever1=ON; lever1_word=1 ;;
        nolever1) lever1=OFF; lever1_word=1 ;;
        flushcut) flushcut=ON ;;
        listflush) listflush=ON ;;
        presentpub) echo "presentpub is part of every drawpath build (give drawpath; presentpub = 0 in --ini keeps the stock bottom page)" >&2; exit 2 ;;
        twocam) m0b=ON; drawpath=ON; twocam=ON ;;
        playtest) playtest=ON ;;
        playtest=*) playtest=ON; play_dir=${arg#playtest=} ;;
        play) play=ON ;;
        play=*) play=ON; play_dir=${arg#play=} ;;
        shoptest) shoptest=ON ;;
        drawcheck) drawcheck=ON ;;
        pklindiag) pklindiag=ON ;;
        pklinstress) pklinstress=ON ;;
        halfart) halfart=box ;;
        halfart=point|halfart=box|halfart=balanced|halfart=balanced[0-9]*) halfart=${arg#halfart=} ;;
        flowcode=lazy) flowcode=ON ;;
        flowcode-plan=*) flowcode_plan=${arg#flowcode-plan=} ;;
        natsurf6wide) natsurf6wide=ON ;;
        cia80) cia80=ON ;;
        knightnew-history) knightnew_history=ON ;;
        knightnew-history=off) knightnew_history=OFF ;;
        gpukick) gpu_kick=ON; gpu_kick_mode=single ;;
        gpukick=multi) gpu_kick=ON; gpu_kick_mode=multi ;;
        gpukick=multi-force) gpu_kick=ON; gpu_kick_mode=multi-force ;;
        gpukick=off) gpu_kick=OFF; gpu_kick_mode=multi ;;
        gpukick-trace) gpu_kick_trace=ON ;;
        knightgpu-texenv=off) knightgpu_texenv=OFF ;;
        knightgpu-compact=off) knightgpu_compact=OFF ;;
        knightgpu-compact=force) knightgpu_compact_force=ON ;;
        sharebuf=off) sharebuf=OFF ;;
        sharebuf=test) sharebuf=ON; sharebuf_test=ON ;;
        sharebuf=fulltest) sharebuf=ON; sharebuf_fulltest=ON ;;
        sharebuf=g1) sharebuf=ON; sharebuf_g2=OFF ;;
        knightgpu-dspe=on) knightgpu_dspe=SESSION ;;
        knightgpu-dspe=scalar) knightgpu_dspe=SCALAR ;;
        knightgpu-dspe=off) knightgpu_dspe=OFF ;;
        aot|aot=auto) aot_mode=auto ;;
        aot=chapters) aot_mode=chapters ;;
        aot=single) aot_mode=single ;;
        aot=off) aot_mode=off ;;
        aot=*) aot_mode=dir; aot_dir=${arg#aot=} ;;
        data=*) data_dir=${arg#data=} ;;
        aot-stress) aot_stress=ON ;;
        memcap=*) memcap=${arg#memcap=} ;;
        openh264=off) openh264=OFF ;;
        reachgate) reachgate=ON ;;
        shots) shots=ON ;;
        publish) publish=ON ;;
        publish-twin) publish_twin=ON ;;
        rebuild=) echo "ERROR: rebuild requires a store-model arm" >&2; exit 2 ;;
        rebuild=*) rebuild_arm=${arg#rebuild=} ;;
        storepackboot) storepackboot=ON ;;
        rosaprobe) rosaprobe=ON ;;
        rosalow=*) rosalow=${arg#rosalow=} ;;
        utfadeprobe) utfadeprobe=ON ;;
        roomstall) roomstall=ON ;;
        bootfast) bootfast=ON ;;
        bsplace) bsplace=ON ;;
        drawbase) drawbase=ON; bsplace=ON ;;
        benchentry) benchentry=ON ;;
        benchadopt) benchadopt=ON ;;
        drawbasepmu) drawbasepmu=ON ;;
        stepbench) stepbench=ON ;;
        labcrash) labcrash=ON ;;
        bubblecheck) bubblecheck=ON ;;
        touchtest) touchtest=ON ;;
        touchqueue) touchtest=ON; touchqueue=ON ;;
        nametrace) touchtest=ON; nametrace=ON ;;
        pacer-observe) pacer_observe=ON ;;
        pacer) pacer_observe=ON; pacer_rule=ON ;;
        pacer-csv-diag) pacer_csv_diag=ON ;;
        roomplan=off) roomplan=OFF ;;
        roomplan-rec) roomplan_rec=ON ;;
        smalltext) smalltext=ON ;;
        smalltext=off) smalltext=OFF ;;
        plain-s) plain_s=ON ;;
        dr-safety) dr_safety=ON ;;
        inputperiod=*) input_period=${arg#inputperiod=} ;;
        inputstall=*) input_stall=${arg#inputstall=} ;;
        spikerec) spikerec=ON ;;
        fallscan) fallscan=ON ;;
        fightgal) fightgal=ON; m0b=ON; drawpath=ON; play=ON; playtest=ON; twocam=ON ;;
        paneltrace) paneltrace=ON ;;
        freewins) freewins=ON ;;
        uttc=off) uttc_mode=OFF ;;
        uttc-force) uttc_mode=FORCE ;;
        dprank=off) dprank_mode=OFF ;;
        dprank-diag) dprank_mode=DIAG ;;
        bfprobe) bfprobe=ON ;;
        dimlightdiag) dimlightdiag=ON ;;
        arenalog) arenalog=ON ;;
        frametrace) frametrace=ON ;;
        asgprobe) asgprobe=ON ;;
        utashadow) utashadow=ON ;;
        flowdiag) flowdiag=ON ;;
        titandiag) titandiag=ON ;;
        exittrail) exittrail=ON ;;
        ballast) ballast=ON ;;
        savefail) savefail=ON ;;
        stalecarry) stalecarry=ON ;;
        substrcursorstats) substrcursorstats=ON ;;
        nowriterfront) writerfront=OFF ;;
        writerfront-fallback) writerfront=FALLBACK ;;
        writerfront-count) writerfront=COUNT ;;
        stripfront) stripfront=ON; stripfront_word=1 ;;
        stripfront-fallback) stripfront=FALLBACK; stripfront_word=1 ;;
        stripfront-count) stripfront=COUNT; stripfront_word=1 ;;
        nostripfront) stripfront=OFF; stripfront_word=1 ;;
        noasgstep) asgstep=OFF ;;
        asgstep-fallback) asgstep=FALLBACK ;;
        asgstep-mutant) asgstep=MUTANT ;;
        nog95burst) g95burst=OFF ;;
        hgskip) [ "$hgskip" = DIAG ] || hgskip=ON ;;
        hgskipdiag) hgskip=DIAG ;;
        towerprof) towerprof=ON ;;
        towerforce1) towerforce=1 ;;
        towerforce2) towerforce=2 ;;
        nol2) ppl2=OFF ;;
        ppforce) ppforce=ON ;;
        typed-census) typed_census=ON ;;
        typed-framelog) typed_framelog=ON ;;
        spdcount) spdcount=ON ;;
        typed) typed=ON ;;
        typed=off) typed=OFF ;;
        typed=*) typed=ON; typed_list=${arg#typed=} ;;
        typed-stats) typed_stats=ON ;;
        typed-stress=*) typed_stress=${arg#typed-stress=} ;;
        late-numeric=*) late_numeric_entry=${arg#late-numeric=} ;;
        aot-region=*) aot_region=${arg#aot-region=} ;;
        repacktest=*) repack_test=${arg#repacktest=} ;;
        repackplans) repack_plans=ON ;;
        *)
            echo "unknown argument '$arg'" >&2
            echo "usage: $0 [undertale|deltarune] [n3ds|o3ds] [Release|RelWithDebInfo|Debug|MinSizeRel] [profile] [heap] [aot|aot=chapters|aot=single|aot=off|aot=<dir>] [data=<game folder>] [aot-stress] [memcap=<KB>] [openh264=off] [reachgate] [shots] [plain-s] [typed|typed=off|typed=all|typed=<list>] [typed-stats] [typed-stress=<n>]" >&2
            exit 2
            ;;
    esac
done
# publish and publish-twin: UNDERTALE's composed release recipe, the two cameras on both models, lever1 on Old only,
# linked plain-S.
if [ "$game" = undertale ] && { [ "$publish" = ON ] || [ "$publish_twin" = ON ]; }; then
    m0b=ON
    drawpath=ON
    play=ON
    twocam=ON
    plain_s=ON
    if [ "$target" = o3ds ]; then lever1=ON; fi
fi
# UNDERTALE links plain-S only (AGENTS.md): every UNDERTALE build (lab, playtest, touchtest and release
# alike) is a Release configuration linked plain-S. DELTARUNE keeps its late-reserve link.
if [ "$game" = undertale ]; then
    if [ "$config" != Release ]; then
        echo "ERROR: UNDERTALE links plain-S only, a Release configuration (this is $config)" >&2
        exit 2
    fi
    plain_s=ON
elif [ "$plain_s" = ON ]; then
    echo 'ERROR: plain-s is the UNDERTALE link' >&2
    exit 2
fi
if [ "$loadaudio_control" = ON ] && { [ "$pcmhash" != ON ] || [ "$game" != undertale ]; }; then
    echo "loadaudio-control requires undertale pcmhash (diagnostic only)" >&2
    exit 2
fi
if [ -n "$halfart" ] && { [ "$game" != undertale ] || [ "$target" != o3ds ]; }; then
    echo "halfart=$halfart is for UNDERTALE on o3ds only (Omega Flowey's art on the Old 3DS); this is $game $target" >&2
    exit 2
fi
case "$input_period" in
    0|8|16) ;;
    *) echo "inputperiod must be 0, 8 or 16 ms" >&2; exit 2 ;;
esac
if ! [[ "$input_stall" =~ ^(0|[1-9][0-9]{0,2}|1000)$ ]]; then
    echo "inputstall must be 0..1000 ms" >&2
    exit 2
fi
input_cmake=()
if [ "$game" = undertale ]; then
    input_cmake=(-DCTRPORT_INPUTLATE_PERIOD_MS="$input_period" -DCTRPORT_INPUTLATE_STALL_MS="$input_stall")
elif [ "$input_period" != 16 ] || [ "$input_stall" != 0 ]; then
    echo "input sampler diagnostics require undertale" >&2
    exit 2
fi
# AOT is on by default: the hardware A/Bs confirmed it for both games on both targets. DELTARUNE gets a
# module per chapter, UNDERTALE (one data.win) a single set.
if [ -z "$aot_mode" ]; then
    aot_mode=auto
fi
if [ "$aot_mode" = auto ]; then
    if [ "$game" = deltarune ]; then aot_mode=chapters; else aot_mode=single; fi
fi
# Typed regions are on by default where prepare.py generates the code.
if [ -z "$typed" ]; then
    case "$aot_mode" in
        chapters|single) typed=ON ;;
        *) typed=OFF ;;
    esac
fi
if [ "$late_numeric_entry" = auto ]; then
    if [ "$game" = undertale ] && [ "$aot_mode" = single ] && [ "$typed" = ON ]; then
        late_numeric_entry=gml_Script_scr_true_lavawaver
    else
        late_numeric_entry=
    fi
elif [ "$late_numeric_entry" = off ]; then
    late_numeric_entry=
fi
if [ -n "$late_numeric_entry" ] && { [ "$game" != undertale ] || [ "$aot_mode" != single ] || [ "$typed" != ON ]; }; then
    echo 'late-numeric requires UNDERTALE with generated single-table typed AOT' >&2
    exit 2
fi
late_numeric_suffix=
if [ "$game" = undertale ] && [ "$aot_mode" = single ] && [ "$typed" = ON ] && [ -z "$late_numeric_entry" ]; then
    late_numeric_suffix=-lnumoff
fi

if [ "$fightgal" = ON ] && { [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; }; then
    echo "ERROR: fightgal is an UNDERTALE gallery build, never a release" >&2
    exit 2
fi
if [ "$paneltrace" = ON ] && { [ "$game" != undertale ] || [ "$drawpath" != ON ] ||
     [ "$publish" = ON ] || [ "$publish_twin" = ON ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; }; then
    echo "ERROR: paneltrace requires an UNDERTALE drawpath lab build, never a release" >&2
    exit 2
fi
if [ "$fallscan" = ON ] && [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
    echo "ERROR: fallscan is a diagnostic build and never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
    exit 2
fi

: "${DEVKITPRO:?DEVKITPRO is not set; install devkitPro and the 3ds-dev group}"
if [ -f /etc/profile.d/devkit-env.sh ]; then
    source /etc/profile.d/devkit-env.sh
fi

here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
rebuild_identity=
if [ -n "$rebuild_arm" ]; then
    if [ "$publish" != ON ] || [[ ! "$rebuild_arm" =~ ^(steam|gog)-$target$ ]] ||
        [ -e "$repo/.git" ] || [ -L "$repo/.git" ]; then
        echo "ERROR: rebuild=<store>-$target requires publish from an extracted source archive" >&2
        exit 2
    fi
    rebuild_identity="$repo/generated/$rebuild_arm/rebuild.json"
    if [ ! -f "$rebuild_identity" ]; then
        echo "ERROR: source archive has no publish rebuild identity for $rebuild_arm" >&2
        exit 2
    fi
fi
build="$repo/build/3ds-$game-$target"
if [ "$game" = undertale ] && [ "${CTRPORT_MUSAHEAD_CONTROL:-0}" = 1 ]; then
    build="$build-musahead-control"
fi
if [ "$input_period" != 16 ] || [ "$input_stall" != 0 ]; then
    build="$build-inputlate-p${input_period}-s${input_stall}"
fi
if [ "$pacer_rule" = ON ]; then
    build="$build-pacer"
elif [ "$pacer_observe" = ON ]; then
    build="$build-pacer-observe"
fi
if [ -n "$record_fail_after" ]; then
    build="$build-recordfail$record_fail_after"
fi
if [ "$pacer_csv_diag" = ON ]; then
    build="$build-pacer-csv-diag"
fi
if [ "$profile" = ON ]; then
    build="$build-profile"
fi
if [ "$heap" = ON ]; then
    build="$build-heap"
fi
if [ "$slotdiag" = ON ]; then
    build="$build-slotdiag"
fi
if [ "$gameend" = ON ]; then
    build="$build-gameend"
fi
if [ "$typed_census" = ON ]; then
    build="$build-census"
fi
if [ "$typed_framelog" = ON ]; then
    build="$build-ft"
fi
if [ "$spdcount" = ON ]; then
    build="$build-spdcount"
fi
if [ "$typed_stats" = ON ] || [ -n "$typed_stress" ]; then
    if [ "$typed" != ON ]; then
        echo "typed-stats and typed-stress=<n> need typed" >&2
        exit 2
    fi
fi
typed_suffix=  # of the build and generated-code folders: -tyoff without typed regions where they are the default
if [ "$typed" = ON ]; then
    if [ "$aot_mode" = dir ]; then typed_suffix=-ty; fi
    if [ -z "$typed_list" ]; then
        if [ "$game" = deltarune ]; then typed_list=all
        elif [ -f "$repo/tools/aot/selection/typed-$game-$target.txt" ]; then typed_list="$repo/tools/aot/selection/typed-$game-$target.txt"
        else typed_list="$repo/tools/aot/selection/typed-$game.txt"; fi
    fi
    if [ "$typed_stats" = ON ]; then build="$build-tystats"; fi
    if [ -n "$typed_stress" ]; then build="$build-tystress$typed_stress"; fi
elif [ "$aot_mode" = chapters ] || [ "$aot_mode" = single ]; then
    typed_suffix=-tyoff
fi
if [ -n "$statedump" ]; then
    build="$build-statedump"
fi
if [ "$audiocap" = ON ]; then
    build="$build-audiocap"
fi
if [ "$pcmhash" = ON ]; then
    build="$build-pcmhash"
fi
if [ "$loadaudio_control" = ON ]; then
    build="$build-loadaudio-control"
fi
if [ "$audiometrics" = ON ]; then
    build="$build-audiometrics"
fi
if [ "$adpcmprobe" = ON ]; then
    build="$build-adpcmprobe"
fi
if [ "$adpcmsfx" = ON ]; then
    build="$build-adpcmsfx"
fi
if [ "$adpcmmusic" = ON ]; then
    build="$build-adpcmmusic"
fi
# The UNDERTALE sound-effect pack (ctr_adpcm_pack.inc) is part of
# UNDERTALE Old builds unless "adpcmpack=off" or an ADPCM prototype word (adpcmprobe/adpcmsfx/adpcmmusic, which own
# the audio factory wrapper) is given; "adpcmpack" adds it to UNDERTALE New. Only a non-default choice names the
# build directory (-adpcmpack, -noadpcmpack).
adpcmpack_default=OFF
if [ "$game" = undertale ] && [ "$target" = o3ds ] && [ "$adpcmprobe$adpcmsfx$adpcmmusic" = OFFOFFOFF ]; then
    adpcmpack_default=ON
fi
if [ -z "$adpcmpack" ]; then
    adpcmpack=$adpcmpack_default
elif [ "$adpcmpack" != "$adpcmpack_default" ]; then
    if [ "$adpcmpack" = ON ]; then build="$build-adpcmpack"; else build="$build-noadpcmpack"; fi
fi
if [ "$adpcmfault" != 0 ]; then
    if [ "$adpcmpack" != ON ]; then
        echo "ERROR: adpcmfault requires the sound pack (adpcmpack); test builds only" >&2
        exit 2
    fi
    build="$build-adpcmfault$adpcmfault"
fi
if [ "$adpcmtestmtime" = ON ]; then
    if [ "$adpcmmusic" != ON ]; then
        echo "ERROR: adpcmtestmtime requires adpcmmusic; test builds only" >&2
        exit 2
    fi
    build="$build-adpcmtestmtime"
fi
if [ "$audio_convert" = ON ]; then
    build="$build-audioconvert"
fi
if [ "$surfcensus" = ON ]; then
    build="$build-surfcensus"
fi
if [ "$vramcensus" = ON ]; then
    build="$build-vramcensus"
fi
if [ "$scissorcensus" = ON ]; then
    if [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: scissorcensus is a test build: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    build="$build-scissorcensus"
fi
if [ "$stackpeak" = ON ]; then
    if [ "$game" != undertale ] || [ "$target" != o3ds ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: stackpeak is an UNDERTALE o3ds test build: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    build="$build-stackpeak"
fi
if [ "$textfit" = ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: textfit is an UNDERTALE test build: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    build="$build-textfit"
fi
if [ "$offdraw" = ON ]; then
    build="$build-offdraw"
fi
if [ "$halfcensus" = ON ]; then
    build="$build-halfcensus"
fi
# UNDERTALE Old draw path lab and playtest builds carry lever1 by default
# (nolever1 is the control), as they carry the strips front. A release takes no default: since the
# release-layout reset its recipe names lever1 itself (rcjoin r15). Not a profile build: "profile" compiles the renderer's timing
# (CTRPORT_RENDER_TIMING), which takes the runner's plain runs out (runner.h, UTK_PLAIN_RUNS) that lever1 needs.
if [ -z "$lever1_word" ] && [ "$drawpath" = ON ] && [ "$game" = undertale ] && [ "$target" = o3ds ] && [ "$profile" != ON ] &&
   [ -z "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
    lever1=ON
fi
if [ "$m0b" = ON ]; then
    if [ "$game" != undertale ]; then
        echo "ERROR: m0b is an UNDERTALE build" >&2
        exit 1
    fi
    # A release may build the composed route (m0b, drawpath, lever1, stripfront), and
    # with drawpath presentpub's page (its ship form). Its test words stay lab only: the recorder and the
    # dual marker.
    if [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ] && { [ "$m0rec" = ON ] || [ "$m0bdual" = ON ]; }; then
        echo "ERROR: m0rec and m0bdual are m0b test builds: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 1
    fi
    if [ ! -f "$repo/engine/src/compose/compose.c" ]; then
        echo "m0b needs the composer sources (engine/src/compose), which this source tree does not have" >&2
        exit 1
    fi
    build="$build-m0b"
    if [ "$m0rec" = ON ]; then build="$build-rec"; fi
    if [ "$m0bdual" = ON ]; then build="$build-dual"; fi
    if [ "$drawpath" = ON ]; then build="$build-drawpath"; fi
    if [ "$lever1" = ON ]; then build="$build-lever1"; fi
    if [ "$twocam" = ON ]; then build="$build-twocam"; fi
fi
if [ "$lever1" = ON ] && { [ "$game" != undertale ] || [ "$target" != o3ds ] || [ "$drawpath" != ON ]; }; then
    echo "ERROR: lever1 is an UNDERTALE Old word with drawpath" >&2
    exit 2
fi
if [ "$rend2timing" = ON ] && { [ "$game" != undertale ] || [ "$target" != o3ds ] || [ "$drawpath" != ON ] ||
    [ "$frametrace" != ON ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; }; then
    echo "ERROR: rend2timing requires UNDERTALE Old with drawpath and frametrace, without a release source URL" >&2
    exit 2
fi
if [ "$lever1" = ON ] && [ "$profile" = ON ]; then
    echo "ERROR: lever1 needs the runner's plain runs, which profile's renderer timing (CTRPORT_RENDER_TIMING) leaves out: give one of the two" >&2
    exit 2
fi
if [ "$flushcut" = ON ]; then
    if [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: flushcut is a lab measurement build: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    if [ "$game" != undertale ] || [ "$drawpath" != ON ]; then
        echo "ERROR: flushcut is UNDERTALE with drawpath (its key's links)" >&2
        exit 2
    fi
    build="$build-flushcut"
fi
if [ "$listflush" = ON ]; then
    if [ "$flushcut" = ON ]; then
        echo "ERROR: listflush and flushcut (its lab form) are the same change: give one" >&2
        exit 2
    fi
    if [ "$game" = deltarune ] && [ "$target" = n3ds ] && [ "$gpu_kick" = ON ]; then
        echo "ERROR: listflush can't go with DELTARUNE New's GPU kick: give gpukick=off" >&2
        exit 2
    fi
    build="$build-listflush"
fi
if [ "$shoptest" = ON ] && [ "$playtest" != ON ]; then
    echo "ERROR: shoptest requires playtest" >&2
    exit 2
fi
if [ "$play" = ON ] || [ "$playtest" = ON ]; then
    if [ "$m0b" != ON ] || { [ "$aot_mode" != single ] && [ "$aot_mode" != auto ]; }; then
        echo "ERROR: Split play changes need m0b and generated AOT (no aot=off or aot=<dir>)" >&2
        exit 1
    fi
    if [ "$play" = ON ] && [ "$drawpath" != ON ]; then
        echo "ERROR: play needs drawpath" >&2
        exit 1
    fi
    if [ -n "$play_dir" ]; then
        if ! ls "$play_dir"/undertale-*.json > /dev/null 2>&1; then
            echo "ERROR: $play_dir has no compose declarations (undertale-*.json)" >&2
            exit 1
        fi
        play_dir=$(cd "$play_dir" && pwd)
    fi
    if [ "$play" = ON ]; then build="$build-playtable"; fi
    if [ "$playtest" = ON ]; then build="$build-play"; fi
fi
if [ "$drawcheck" = ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: drawcheck is an UNDERTALE test build: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    build="$build-drawcheck"
fi
if [ "$pklindiag" = ON ]; then
    build="$build-pklindiag"
fi
if [ "$pklinstress" = ON ]; then
    build="$build-pklinstress"
fi
if [ -n "$halfart" ]; then
    build="$build-halfart$halfart"
fi
if [ "$natsurf6wide" = ON ]; then
    build="$build-ns6wide"
fi
if [ "$cia80" = ON ]; then
    if [ "$game" != deltarune ] || [ "$target" != o3ds ]; then
        echo "cia80 requires deltarune o3ds; its .3dsx is not the ordinary HBL artifact" >&2
        exit 2
    fi
    build="$build-cia80"
fi
if [ "$flowcode" = ON ]; then build="$build-flowcode"; fi
# Knight GPU-1 (z_knightnew_history.c) is part of DELTARUNE New builds unless "knightnew-history=off".
if [ -z "$knightnew_history" ]; then
    if [ "$game" = deltarune ] && [ "$target" = n3ds ]; then knightnew_history=ON; else knightnew_history=OFF; fi
elif [ "$knightnew_history" = OFF ] && [ "$game" = deltarune ] && [ "$target" = n3ds ]; then
    build="$build-noknighthist"
fi
if [ "$knightgpu_texenv" = OFF ] && [ "$game" = deltarune ] && [ "$target" = n3ds ]; then
    build="$build-nokte"
fi
if [ "$knightgpu_compact" = OFF ] && [ "$game" = deltarune ] && [ "$target" = n3ds ]; then
    build="$build-nokgc"
elif [ "$knightgpu_compact_force" = ON ] && [ "$game" = deltarune ] && [ "$target" = n3ds ]; then
    build="$build-kgcforce"
fi
if [ "$game" = deltarune ] && [ "$target" = n3ds ]; then
    if [ "$sharebuf" = OFF ]; then build="$build-nosb"; elif [ "$sharebuf_test" = ON ]; then build="$build-sbtest"; elif [ "$sharebuf_fulltest" = ON ]; then build="$build-sbfull"; elif [ "$sharebuf_g2" = OFF ]; then build="$build-sbg1"; fi
fi
# knightgpu-dspe=off/scalar share the build and generated-code directories with the ON build (an A/B that differs
# only by the draw_surface_part_ext path); switching regenerates the AOT code.
if [ -n "$knightgpu_dspe" ] && [ "$knightgpu_dspe" != OFF ] && { [ "$game" != deltarune ] || [ "$target" != n3ds ]; }; then
    echo "knightgpu-dspe=on|scalar is for DELTARUNE New" >&2
    exit 2
fi
if [ -z "$knightgpu_dspe" ]; then
    if [ "$game" = deltarune ] && [ "$target" = n3ds ]; then knightgpu_dspe=SESSION; else knightgpu_dspe=OFF; fi
fi
if [ -n "$memcap" ]; then
    build="$build-cap$memcap"
fi
if [ "$reachgate" = ON ]; then
    build="$build-reachgate"
fi
if [ "$shots" = ON ]; then
    build="$build-shots"
fi
if [ "$rosaprobe" = ON ]; then
    build="$build-rosaprobe"
fi
if [ -n "$rosalow" ]; then
    build="$build-rosalow$rosalow"
fi
if [ "$utfadeprobe" = ON ]; then
    build="$build-utfadeprobe"
fi
if [ "$bsplace" = ON ]; then
    build="$build-bsplace"
fi
if [ "$drawbase" = ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: drawbase is an UNDERTALE measurement build, never a release" >&2
        exit 2
    fi
    build="$build-drawbase"
fi
if [ "$benchentry" = ON ]; then
    if [ "$game" != undertale ] || [ "$m0b" != ON ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: benchentry is an UNDERTALE m0b measurement build, never a release" >&2
        exit 2
    fi
    build="$build-benchentry"
fi
if [ "$benchadopt" = ON ]; then
    if [ "$game" != undertale ] || [ "$target" != o3ds ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: benchadopt is an Old UNDERTALE measurement build, never a release" >&2
        exit 2
    fi
    build="$build-benchadopt"
fi
if [ "$drawbasepmu" = ON ]; then
    if [ "$drawbase" != ON ] || [ "$target" != o3ds ]; then
        echo "ERROR: drawbasepmu requires the UNDERTALE Old drawbase measurement build" >&2
        exit 2
    fi
    build="$build-drawbasepmu"
fi
if [ "$stepbench" = ON ]; then
    if [ "$drawbasepmu" != ON ]; then
        echo "ERROR: stepbench requires drawbasepmu" >&2
        exit 2
    fi
    build="$build-stepbench"
fi
if [ "$labcrash" = ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ] || [ "$exittrail" = ON ]; then
        echo "ERROR: labcrash is an UNDERTALE test build: never a release (CTRPORT_RELEASE_SOURCE_URL) or with exittrail" >&2
        exit 2
    fi
    build="$build-labcrash"
fi
if [ "$roomstall" = ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: roomstall is an UNDERTALE test build: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    build="$build-roomstall"
fi
if [ "$bootfast" = ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: bootfast is an UNDERTALE test build: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    build="$build-bootfast"
fi
if [ "$bubblecheck" = ON ]; then
    build="$build-bubblecheck"
fi
if [ "$touchtest" = ON ]; then
    build="$build-touchtest"
fi
if [ "$touchqueue" = ON ]; then
    build="$build-touchqueue"
fi
if [ "$nametrace" = ON ]; then
    build="$build-nametrace"
fi
if [ "$roomplan" = OFF ]; then
    build="$build-noplan"
fi
if [ "$roomplan_rec" = ON ]; then
    build="$build-rprec"
fi
if [ "$spikerec" = ON ]; then
    build="$build-spikerec"
fi
if [ "$fallscan" = ON ]; then
    build="$build-fallscan"
fi
if [ "$fightgal" = ON ]; then
    build="$build-fightgal"
fi
if [ "$paneltrace" = ON ]; then
    build="$build-paneltrace"
fi
if [ "$freewins" = ON ]; then
    build="$build-freewins"
fi
if [ "$uttc_mode" = OFF ]; then
    build="$build-nouttc"
elif [ "$uttc_mode" = FORCE ]; then
    build="$build-uttcforce"
fi
if [ "$dprank_mode" = OFF ]; then
    build="$build-nodprank"
elif [ "$dprank_mode" = DIAG ]; then
    build="$build-dprankdiag"
fi
if [ "$bfprobe" = ON ]; then
    build="$build-bfprobe"
fi
if [ "$dimlightdiag" = ON ]; then
    if [ "$game" != undertale ]; then
        echo "ERROR: dimlightdiag requires undertale" >&2
        exit 2
    fi
    build="$build-dimlightdiag"
fi
if [ "$arenalog" = ON ]; then
    build="$build-arenalog"
fi
if [ "$asgprobe" = ON ]; then
    build="$build-asgprobe"
fi
if [ "$utashadow" = ON ]; then
    build="$build-utashadow"
fi
if [ "$frametrace" = ON ]; then
    build="$build-frametrace"
fi
if [ "$titandiag" = ON ]; then
    build="$build-titandiag"
fi
if [ "$exittrail" = ON ]; then
    build="$build-exittrail"
fi
if [ "$ballast" = ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ] || [ "$dimlightdiag" = ON ]; then
        echo "ERROR: ballast is an UNDERTALE test build: never a release (CTRPORT_RELEASE_SOURCE_URL) or with dimlightdiag" >&2
        exit 2
    fi
    build="$build-ballast"
fi
if [ "$savefail" = ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ] || [ "$ballast" = ON ]; then
        echo "ERROR: savefail is an UNDERTALE test build: never a release (CTRPORT_RELEASE_SOURCE_URL) or with ballast" >&2
        exit 2
    fi
    build="$build-savefail"
fi
if [ "$stalecarry" = ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: stalecarry is an UNDERTALE diagnostic build: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    build="$build-stalecarry"
fi
if [ "$substrcursorstats" = ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: substrcursorstats requires an UNDERTALE diagnostic build" >&2
        exit 2
    fi
    build="$build-substrcursorstats"
fi
if [ "$flowdiag" = ON ]; then
    build="$build-flowdiag"
fi
case "$writerfront" in
    OFF) build="$build-nowriterfront" ;;
    FALLBACK) build="$build-writerfront-fallback" ;;
    COUNT) build="$build-writerfront-count" ;;
esac
# The draw path's UNDERTALE Old builds (backend 2: the lab composite, the playtest, and a release that gives
# drawpath) carry the strips front by default (nostripfront is the control).
# Release and default builds without drawpath do not. The front draws only with
# compose_m0b_fastrow bit 524288 (ctr_m0b.inc m0bStripfrontArm); without it the build draws as with nostripfront.
if [ -z "$stripfront_word" ] && [ "$drawpath" = ON ] && [ "$game" = undertale ] && [ "$target" = o3ds ] &&
   [ "$writerfront" != OFF ]; then
    stripfront=ON
fi
if [ "$stripfront" != OFF ]; then
    if [ "$game" != undertale ] || [ "$target" != o3ds ] || [ "$writerfront" = OFF ]; then
        echo "ERROR: stripfront is UNDERTALE Old's, in a writerfront build" >&2
        exit 2
    fi
    case "$stripfront" in
        ON) build="$build-stripfront" ;;
        FALLBACK) build="$build-stripfront-fallback" ;;
        COUNT) build="$build-stripfront-count" ;;
    esac
fi
if [ "$asgstep" != ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: noasgstep, asgstep-fallback and asgstep-mutant are UNDERTALE test builds: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    case "$asgstep" in
        OFF) build="$build-noasgstep" ;;
        FALLBACK) build="$build-asgstep-fallback" ;;
        MUTANT) build="$build-asgstep-mutant" ;;
    esac
fi
if [ "$g95burst" != ON ]; then
    if [ "$game" != undertale ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: nog95burst is an UNDERTALE test build: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    build="$build-nog95burst"
fi
if [ "$towerprof" = ON ]; then
    build="$build-towerprof"
fi
if [ "$hgskip" != OFF ]; then
    if [ "$stripfront" != ON ] || [ "$drawpath" != ON ] || [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "ERROR: hgskip/hgskipdiag are lab words of UNDERTALE Old stripfront + drawpath builds: never a release (CTRPORT_RELEASE_SOURCE_URL)" >&2
        exit 2
    fi
    if [ "$hgskip" = DIAG ]; then build="$build-hgskipdiag"; else build="$build-hgskip"; fi
fi
if [ "$towerforce" != 0 ]; then
    build="$build-towerforce$towerforce"
fi
if [ "$ppl2" = OFF ]; then
    build="$build-nol2"
fi
if [ "$ppforce" = ON ]; then
    build="$build-ppforce"
fi
if [ "$publish" = ON ]; then
    build="$repo/build/3ds-$game-$target-publish"
elif [ "$publish_twin" = ON ]; then
    build="$repo/build/3ds-$game-$target-publish-twin"
fi
if [ "$storepackboot" = ON ]; then
    if [ "$game" != undertale ] || [ "$target" != o3ds ] || [ "$publish" = ON ] ||
       [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ] || [ "${CTRPORT_PLAYER_BUILD:-}" = 1 ]; then
        echo "ERROR: storepackboot is an Old UNDERTALE lab build only" >&2
        exit 2
    fi
    build="$build-storepackboot"
fi
chapters=
if [ "$aot_mode" = chapters ]; then
    if [ "$game" != deltarune ]; then
        echo "aot=chapters is for DELTARUNE (one module per chapter)" >&2
        exit 2
    fi
    aot_mode=auto
    chapters=1
elif [ "$aot_mode" = single ]; then
    aot_mode=auto
    if [ "$game" = deltarune ]; then
        build="$build-single"
    fi
fi
if [ "$aot_mode" = auto ]; then
    build="$build$typed_suffix$late_numeric_suffix"
elif [ "$aot_mode" = dir ]; then
    build="$build-aot$typed_suffix"
    if [ "$aot_stress" = ON ]; then
        build="$build-stress"
    fi
fi

# Select the CMake tree before preparing any of its inputs. Publish already has its own public path.
release_source_url=${CTRPORT_RELEASE_SOURCE_URL:-}
if [ "$publish" = ON ]; then
    if [ -z "$release_source_url" ]; then
        echo 'ERROR: publish requires CTRPORT_RELEASE_SOURCE_URL' >&2
        exit 2
    fi
elif [ -n "$release_source_url" ]; then
    build="$build-release"
fi
# The paused arm must still link and package. A hot pad can abort the link on address drift alone.
dr_link=()
if [ "$dr_safety" = ON ]; then
    if [ "$game" != deltarune ] || [ "$target" != o3ds ] || [ "$config" != Release ] ||
       [ -z "$release_source_url" ] || [ "$publish" = ON ] || [ "$publish_twin" = ON ]; then
        echo 'ERROR: dr-safety requires a DELTARUNE Old Release with source URL and no publish' >&2
        exit 2
    fi
    build="$build-dr-safety"
    dr_link=(-DCTRPORT_HOTPIN:BOOL=OFF)
fi
link_only=${CTRPORT_LINK_ONLY:-0}
if [ "$link_only" = 1 ] && { [ -n "$release_source_url" ] || [ "$publish_twin" = ON ] ||
   [ "${CTRPORT_PLAYER_BUILD:-0}" = 1 ] || [ "${CTRPORT_BUILD_RECEIPT:-0}" = 1 ]; }; then
    echo 'ERROR: link-only builds cannot produce releases, player packages or package receipts' >&2
    exit 2
fi

# Keep long lab recipes within a 240-character object path budget, including compiler temporaries.
# The worker opts in and still checks the configured object paths. Local scripts use the original names.
build_name=${build##*/}
build_name_limit=72
if [ "${CTRPORT_LEGION_BUILD:-0}" = 1 ] && [ -z "$release_source_url" ] &&
   [ "${#build_name}" -gt "$build_name_limit" ]; then
    if command -v sha256sum > /dev/null; then
        build_name_hash=$(printf '%s' "$build_name" | sha256sum)
    else
        build_name_hash=$(printf '%s' "$build_name" | shasum -a 256)
    fi
    # Leave room for the separator and 12 hex digits of the full name's digest.
    short_name="${build_name:0:build_name_limit-13}-${build_name_hash:0:12}"
    printf 'Build directory shortened: %s -> %s\n' "$build_name" "$short_name"
    build="${build%/*}/$short_name"
fi

# Two invocations of the same recipe can still select the same directory (e.g. data= or build type).
# Only the contender that removes the exact dead owner's marker may remove the lock directory.
# An ownerless directory (an old script or interrupted acquisition) must be left alone.
source "$here/python.sh"
release_windows_profile_env
release_find_python
build_lock=$build/.building
build_lock_refuse() {
    printf 'ERROR: cannot acquire %s: %s\n' "$build_lock" "$1" >&2
    exit 2
}
mkdir -p "$build"
build_owner=$$
if [[ "$OSTYPE" == msys* || "$OSTYPE" == cygwin* ]]; then
    # MSYS PIDs do not span devkitPro and Git Bash. Record the native PID.
    build_owner=$(< "/proc/$$/winpid")
fi
build_owner_gone() {
    local probe
    if [[ "$OSTYPE" == msys* || "$OSTYPE" == cygwin* ]]; then
        "${python[@]}" -X utf8 -I -c '
import ctypes as c
from ctypes import wintypes as w
import sys

k = c.WinDLL("kernel32", use_last_error=True)
k.OpenProcess.argtypes = (w.DWORD, w.BOOL, w.DWORD)
k.OpenProcess.restype = w.HANDLE
h = k.OpenProcess(0x00100000, False, int(sys.argv[1]))  # SYNCHRONIZE
if h:
    gone = k.WaitForSingleObject(w.HANDLE(h), 0) == 0  # WAIT_OBJECT_0
    k.CloseHandle(w.HANDLE(h))
else:
    gone = c.get_last_error() == 87  # ERROR_INVALID_PARAMETER: no such PID
sys.exit(not gone)
' "$1"
    else
        # Permission errors do not prove absence.
        ! probe=$(LC_ALL=C kill -0 -- "$1" 2>&1) && [[ $probe == *': No such process' ]]
    fi
}
if ! mkdir -- "$build_lock" 2>/dev/null; then
    markers=("$build_lock"/owner.*)
    if [ "${#markers[@]}" != 1 ] || [ ! -d "${markers[0]}" ] ||
       [[ ! ${markers[0]##*/} =~ ^owner\.([1-9][0-9]{0,9})\.[[:alnum:]]{8}$ ]]; then
        build_lock_refuse 'no valid recorded owner; check the directory before removing it'
    fi
    owner=${BASH_REMATCH[1]}
    build_owner_gone "$owner" || build_lock_refuse "recorded owner PID $owner is live or cannot be checked"
    rmdir -- "${markers[0]}" || build_lock_refuse 'owner changed during stale-lock recovery'
    rmdir -- "$build_lock"
    mkdir -- "$build_lock" || build_lock_refuse 'another build acquired the directory'
    printf 'Reclaimed %s from dead owner PID %s\n' "$build_lock" "$owner"
fi
build_pid=
build_owner_marker=
finish_build() {
    local status=$?
    # Finalization must finish even after a second cancellation or a cleanup I/O error.
    trap '' INT TERM HUP
    set +e
    # Fail closed: a run that does not finish (make, a generator, a check or a signal) leaves no package or receipt in
    # its directory, so nothing takes an earlier run's .3dsx or .cia for this one's (as a script that copies one
    # beside a failed make would). The next run's make writes them again.
    if [ "$status" != 0 ]; then
        if rm -f -- "$build"/*.3dsx "$build"/*.cia "$build"/*.3dsx.receipt.json "$build"/*.cia.receipt.json; then
            echo "ERROR: exit $status, no package left in $build" >&2
        else
            echo "ERROR: exit $status, package cleanup failed in $build" >&2
        fi
    fi
    if [ -n "$build_pid" ]; then
        "${local_build_slot[@]}" release "$build_pid" ||
            echo 'Local build slot cleanup deferred until the shell exits.' >&2
    fi
    if [ -n "$build_owner_marker" ]; then rmdir -- "$build_owner_marker"; fi
    rmdir -- "$build_lock"
    exit "$status"
}
trap finish_build EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
trap 'exit 129' HUP
build_owner_marker=$(mktemp -d "$build_lock/owner.$build_owner.XXXXXXXX")

# Release or development build: CTRPORT_RELEASE_SOURCE_URL set or not. CMake keeps the URL in the build directory's
# cache, so a directory configured once as a release stayed a release when a later run left the variable unset: that
# "development" build was the release, byte for byte. The cache never decides the kind. A
# directory configured as the other kind is refused (never silently rebuilt either way: a release run that lost its
# variable must not quietly become a development build), and the URL is always passed, empty for development.
if [ -e "$build/CMakeCache.txt" ]; then
    # The cache's kind comes only from one plain CTRPORT_RELEASE_SOURCE_URL:TYPE= entry (an empty value is
    # development). A cache that is unreadable, holds NUL bytes, or has no such entry, two of them or another
    # spelling of the key is refused, never taken as development: a damaged release cache must not become a
    # development build either.
    release_cache=$build/CMakeCache.txt
    cache_entries=
    cache_bad=
    if [ ! -f "$release_cache" ] || [ ! -r "$release_cache" ]; then
        cache_bad="it cannot be read"
    elif [ "$(tr -d '\000' < "$release_cache" | wc -c)" -ne "$(wc -c < "$release_cache")" ]; then
        cache_bad="it holds NUL bytes"
    elif ! cache_entries=$(LC_ALL=C grep -a -E '^[[:space:]]*"?CTRPORT_RELEASE_SOURCE_URL"?[[:space:]]*(:[^=]*)?=' "$release_cache"); then
        cache_bad="it has no CTRPORT_RELEASE_SOURCE_URL entry"
    elif [ "$(printf '%s\n' "$cache_entries" | wc -l)" -ne 1 ]; then
        cache_bad="it has more than one CTRPORT_RELEASE_SOURCE_URL entry"
    elif ! printf '%s\n' "$cache_entries" | LC_ALL=C grep -q -E '^CTRPORT_RELEASE_SOURCE_URL:[A-Z]+='; then
        cache_bad="its CTRPORT_RELEASE_SOURCE_URL entry is not spelled CTRPORT_RELEASE_SOURCE_URL:TYPE="
    fi
    if [ -n "$cache_bad" ]; then
        echo "ERROR: $build's CMakeCache.txt does not say whether it is a release or development build: $cache_bad." >&2
        echo "Delete $build and build again." >&2
        exit 2
    fi
    cached_release_url=${cache_entries#*=}
    cached_release_url=${cached_release_url%$'\r'}
    release_kind=development
    if [ -n "$release_source_url" ]; then release_kind=release; fi
    cached_kind=development
    if [ -n "$cached_release_url" ]; then cached_kind=release; fi
    if [ "$release_kind" != "$cached_kind" ]; then
        echo "ERROR: $build holds a $cached_kind build${cached_release_url:+ ($cached_release_url)}, but this is a $release_kind build (CTRPORT_RELEASE_SOURCE_URL ${release_source_url:-unset})." >&2
        echo "Build the other kind in a fresh directory: delete $build, or set CTRPORT_RELEASE_SOURCE_URL to match it." >&2
        exit 2
    fi
    # The link: a directory configured for the other link (a pre-switch frozen tree under a now plain-S name, or the
    # reverse) is refused, never relinked or reused as this one. A cache with no CTRPORT_PLAIN_S predates plain-S: frozen.
    cached_plain_s=$(LC_ALL=C sed -n 's/^CTRPORT_PLAIN_S:BOOL=\(ON\|OFF\)\r\{0,1\}$/\1/p' "$release_cache")
    if [ -z "$cached_plain_s" ] && LC_ALL=C grep -a -q -E '^[[:space:]]*"?CTRPORT_PLAIN_S"?[[:space:]]*(:[^=]*)?=' "$release_cache"; then
        echo "ERROR: $build's CMakeCache.txt has a CTRPORT_PLAIN_S entry that is not CTRPORT_PLAIN_S:BOOL=ON or OFF." >&2
        echo "Delete $build and build again." >&2
        exit 2
    fi
    if [ "${cached_plain_s:-OFF}" != "$plain_s" ]; then
        echo "ERROR: $build holds a CTRPORT_PLAIN_S=${cached_plain_s:-OFF} link, but this build is CTRPORT_PLAIN_S=$plain_s." >&2
        echo "Build the other link in a fresh directory: delete $build." >&2
        exit 2
    fi
fi
release_source=(-DCTRPORT_RELEASE_SOURCE_URL="$release_source_url")

inputs="$build/inputs"
# A native path for Python on Windows (the py launcher is a Windows program); a no-op elsewhere.
native_path() {
    if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi
}
# Said when an "aot" build goes on without AOT: before the build, and again after it so it isn't lost in the output.
aot_warn() {
    {
        echo
        echo "WARNING: ${1:-building} WITHOUT AOT: $aot_skip."
        echo "WARNING: GML then runs in the interpreter only, slower in heavy scenes."
        echo "WARNING: aot=off builds without AOT and without this warning."
        echo
    } >&2
}
# Keep native support and generated event bindings in agreement. Other targets
# retain their original generated code and native image.
if [ "$game" = deltarune ] && [ "$target" = n3ds ] &&
    { [ -n "$chapters" ] || { [ "$aot_mode" = dir ] && [ -f "$aot_dir/aot_modules.txt" ]; }; }; then
    export CTRPORT_WEIRDSHD_PINWHEEL="${CTRPORT_WEIRDSHD_PINWHEEL:-1}"
else
    export CTRPORT_WEIRDSHD_PINWHEEL=0
fi
python_executable=$(release_python_executable)
publish_home=
# The published download shows the release HOME label (v<VERSION>, release publisher), and so does its lab twin,
# which must equal it byte for byte up to the RomFS (smdh.cmake RELEASE_LABEL). Every other build keeps its source label.
smdh_release_label=OFF
if [ "$publish" = ON ] || [ "$publish_twin" = ON ]; then
    smdh_release_label=ON
    if { [ "$publish" = ON ] && [ "$publish_twin" = ON ]; } ||
        [ "$game" != undertale ] || [ -z "${CTRPORT_RELEASE_SOURCE_URL:-}" ] ||
        [ "$roomplan" != ON ] || [ "$smalltext" = OFF ] || [ "$aot_mode" != auto ]; then
        echo "ERROR: publish and publish-twin require UNDERTALE release, AOT, room plans and Crisp" >&2
        exit 2
    fi
    data_dir=${data_dir:-${CTRPORT_UNDERTALE_DATA:-}}
    if [ -z "$data_dir" ] || [ ! -f "$data_dir/data.win" ] || [ -z "${python:-}" ]; then
        echo "ERROR: publish needs Python and an explicit verified Windows game folder" >&2
        exit 2
    fi
    publish_checker=$(native_path "$repo/tools/release/prebuilt_download.py")
    publish_args=("$target" --game-data "$(native_path "$data_dir")" --build "$(native_path "$build")")
    if [ "$publish" = ON ]; then
        publish_args+=("--source-url=$CTRPORT_RELEASE_SOURCE_URL" "--build-word=$config")
        for word in "${receipt_words[@]}"; do
            [[ "$word" == rebuild=* ]] && continue
            publish_args+=("--build-word=$word")
        done
    fi
    if [ -n "$rebuild_arm" ]; then publish_args+=(--rebuild-arm "$rebuild_arm"); fi
    "${python[@]}" -X utf8 -I "$publish_checker" stage-home "${publish_args[@]}"
    publish_home=$build/publish-home
fi
archive_rebuild=
if [ -n "$rebuild_identity" ]; then archive_rebuild=$(native_path "$rebuild_identity"); fi
generator_failed() {
    echo "$1" >&2
    if [ "$publish" = ON ] || [ "$publish_twin" = ON ]; then exit 1; fi
}
# datarefuse (playblocker #8): UNDERTALE builds only from an unmodified Steam or GOG data.win. The console stops
# for the opposite Windows store and warns for unknown files. Other build inputs stop here with the
# reason; no data folder found (exit 3) leaves the size empty, as before.
data_size=
publish_sfx_pack=
touch_original_table=OFF
if [ "$game" = undertale ]; then
    input_args=(--build-input undertale --include-path --cache "$(native_path "$repo/build/data-versions-$game")")
    if [ -n "$data_dir" ]; then input_args+=(--data "$(native_path "$data_dir")"); fi
    # The Old publish and lab twin must differ in only the two bench catalogs.
    if [ "$target" = o3ds ] && { [ "$publish" = ON ] || [ "$publish_twin" = ON ] || [ "$storepackboot" = ON ] ||
        { [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ] && [ "${CTRPORT_PLAYER_BUILD:-}" != 1 ] && [ "$adpcmpack" = ON ]; }; }; then
        publish_sfx_pack="$build/publish-sfx/adpcm-sfx.dtsp"
    fi
    set +e
    verified_input=$("${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/data_versions.py")" "${input_args[@]}")
    rc=$?
    set -e
    verified_input=${verified_input//$'\r'/}
    if [ "$rc" = 3 ]; then data_size=
    elif [ "$rc" != 0 ]; then exit "$rc"
    else
        data_size=${verified_input%%$'\n'*}
        "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/touch_original.py")" \
            "${verified_input#*$'\n'}" "$(native_path "$build/touch-original/draws.inc")"
        touch_original_table=ON
    fi
    if [ -n "$publish_sfx_pack" ]; then
        if [ "$rc" != 0 ] || [ "$adpcmpack" != ON ]; then
            echo "ERROR: the Old UNDERTALE RomFS sound pack requires verified game data and adpcmpack" >&2
            exit 2
        fi
        "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/audio/sfxpack.py")" \
            --data-win "${verified_input#*$'\n'}" --out "$(native_path "$publish_sfx_pack")" --require-known
    fi
    # hitcheck: UT omits the PC region specialization. FUNC covers every GM1.4
    # builtin call, including interpreted code; stop if future data needs it.
    region_args=()
    if [ -n "$data_dir" ]; then region_args+=(--data "$(native_path "$data_dir")"); fi
    set +e
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/hitcheck_guard.py")" "${region_args[@]}"
    rc=$?
    set -e
    if [ "$rc" = 0 ]; then :
    elif [ "$rc" != 3 ]; then exit "$rc";
    fi
fi
# The shared cache of derived tables (tools/aot/derived_cache.py: the AOT code and the font and item tables), beside the
# compile cache: a table made from the same game data by the same generator code in another tree is taken from it. A
# release build always runs these generators.
# Use source imports in both producers and their Python worker processes. -B alone still reads old bytecode.
derived_python=(-I -B -X "pycache_prefix=$(native_path "$repo/build/.derived-pycache-$BASHPID-$RANDOM-$RANDOM")")
if [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
    derived_cache_args=(--cache-off "release build")
elif [ "${CTRPORT_CCACHE:-1}" = 0 ]; then
    derived_cache_args=(--cache-off "CTRPORT_CCACHE=0")
elif [ -n "${CTRPORT_CCACHE_DIR:-}" ]; then
    derived_cache_args=(--cache-dir "$(native_path "${CTRPORT_CCACHE_DIR%/}-derived")")
else
    derived_cache_args=(--cache-off "CTRPORT_CCACHE_DIR unset")
fi
# prepare.py checks the same version table before using even an up-to-date AOT
# result. Check non-AOT/custom-code builds too, without generating anything.
if [ "$aot_mode" != auto ] && [ -n "${python:-}" ]; then
    version_args=(--check-only --game "$game" --target "$target" --out "$(native_path "$repo/build/data-versions-$game")")
    if [ -n "$data_dir" ]; then version_args+=(--data "$(native_path "$data_dir")"); fi
    set +e
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/prepare.py")" "${version_args[@]}"
    rc=$?
    set -e
    if [ "$rc" != 0 ] && [ "$rc" != 3 ]; then exit "$rc"; fi
fi
if [ "$aot_mode" = auto ]; then
    echo "AOT: using ${python[*]} ($(command -v "${python[0]}"))"
    # Keep CMake's build/aot-... object paths stable for the layout gate's qualified object inventory.
    gen="$build/build/aot-$game-$target${chapters:+-chapters}$typed_suffix$late_numeric_suffix"
    # knightgpu dspe: tools/aot/typed.py's draw_surface_part_ext calls (DELTARUNE New); prepare.py's fingerprint counts it.
    case "$knightgpu_dspe" in
        SESSION) export CTRPORT_AOT_DSPE=session ;;
        SCALAR) export CTRPORT_AOT_DSPE=scalar ;;
        *) unset CTRPORT_AOT_DSPE ;;
    esac
    # knightgpu dspe's room gate: every room hash in vine_titancpu.inc's knGate must name its intended room in this game
    # data (tools/aot/check_dspe_gate.py), so a wrong constant fails the build; exit 3 (no game data) goes on.
    if [ "$knightgpu_dspe" = SESSION ]; then
        gate_args=(--source "$(native_path "$here/source/vine_titancpu.inc")")
        if [ -n "$data_dir" ]; then gate_args+=(--data "$(native_path "$data_dir")"); fi
        set +e
        "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/check_dspe_gate.py")" "${gate_args[@]}"
        rc=$?
        set -e
        if [ "$rc" = 2 ]; then
            echo "dspe gate: tools/aot/check_dspe_gate.py failed" >&2
            exit 2
        fi
        rc=0
    fi
    prep_args=(--game "$game" --target "$target" --out "$(native_path "$gen")" ${chapters:+--chapters} "${derived_cache_args[@]}")
    # playtest: the play table beside the code (DIR/aot_play.c), from the compose declarations the pack is made from.
    if [ "$play" = ON ] || [ "$playtest" = ON ]; then
        prep_args+=(--compose)
        if [ -n "$play_dir" ]; then prep_args+=(--compose-dir "$(native_path "$play_dir")"); fi
    fi
    if [ -n "$late_numeric_entry" ]; then prep_args+=(--late-numeric "$late_numeric_entry"); fi
    if [ "$typed" = ON ]; then
        if [ "$typed_list" = all ]; then prep_args+=(--typed all); else prep_args+=(--typed "$(native_path "$typed_list")"); fi
    fi
    if [ -n "$data_dir" ]; then
        prep_args+=(--data "$(native_path "$data_dir")")
    fi
    set +e
    CTRPORT_ARCHIVE_REBUILD="$archive_rebuild" \
        "${python[@]}" -X utf8 "${derived_python[@]}" "$(native_path "$repo/tools/aot/prepare.py")" "${prep_args[@]}"
    rc=$?
    set -e
    if [ "$rc" = 0 ]; then
        aot_dir=$gen
        if [ "$play" = ON ] || [ "$playtest" = ON ]; then
            if [ ! -s "$gen/aot_play.c" ]; then
                echo "ERROR: tools/aot/prepare.py --compose made no play table ($gen/aot_play.c)" >&2
                exit 1
            fi
        fi
    elif [ "$rc" = 3 ]; then
        GAME=$(printf '%s' "$game" | tr '[:lower:]' '[:upper:]')
        aot_skip="no $GAME game data found (pass data=<game folder>, or set \$CTRPORT_${GAME}_DATA)"
        aot_warn
    else
        echo "AOT: tools/aot/prepare.py failed (exit $rc); aot=off builds without AOT" >&2
        exit "$rc"
    fi
    if [ "$aot_stress" = ON ]; then
        echo "aot-stress needs aot=<dir>" >&2
        exit 2
    fi
elif [ "$aot_mode" = dir ]; then
    aot_dir=$(cd "$aot_dir" && pwd)
elif [ "$aot_stress" = ON ]; then
    echo "aot-stress needs aot=<dir>" >&2
    exit 2
fi

# Preparation may continue without game data. Only chapter modules can call
# the native event wrappers; single-AOT and interpreted builds leave them off.
if [ -z "$aot_dir" ] || [ ! -f "$aot_dir/aot_modules.txt" ]; then
    export CTRPORT_WEIRDSHD_PINWHEEL=0
fi

# UNDERTALE's battle-grid runs: private build input in both AOT and interpreted builds.
# The fixed runtime slot and draw path are unchanged; no sprite coordinates are kept in source.
pixgrid_runs=
if [ "$game" = undertale ]; then
    if [ -z "${python:-}" ]; then
        echo "Battle grid: Python and the player's UNDERTALE data are required" >&2
        exit 3
    fi
    grid="$inputs/pixgrid/pixgrid_runs.inc"
    grid_args=(--out "$(native_path "$grid")")
    if [ -n "$data_dir" ]; then grid_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/pixgrid.py")" "${grid_args[@]}"
    pixgrid_runs=$grid
    prompt_args=(--out "$(native_path "$inputs/pixgrid")")
    if [ -n "$data_dir" ]; then prompt_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/btnprompt_build.py")" "${prompt_args[@]}"
    # UNDERTALE Old's covered-star key (tools/aot/dskip.py; the no-key values when the data isn't a checked version).
    skip_args=(--out "$(native_path "$inputs/pixgrid/dskip_key.inc")")
    if [ -n "$data_dir" ]; then skip_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/dskip.py")" "${skip_args[@]}"
    # UNDERTALE Old's border-self objects for the border run (tools/aot/borderrun.py; an empty list when the data
    # isn't a checked version).
    run_args=(--out "$(native_path "$inputs/pixgrid/borderrun_objects.inc")")
    if [ -n "$data_dir" ]; then run_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/borderrun.py")" "${run_args[@]}"
    # The Ruins Froggit's 3DS Mode hint (tools/aot/froghint.py; rows that never match when the data isn't a known version).
    frog_args=(--out "$(native_path "$inputs/pixgrid/froghint_guards.inc")")
    if [ -n "$data_dir" ]; then frog_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/froghint.py")" "${frog_args[@]}"
fi

# The loading screens' art (z_loadscreen.c), cut from the player's own files (tools/aot/loadscreen_art.py) into the
# RomFS: both games' first time setup line, and DELTARUNE's loading text and Chapter 3's dog. Without known game files
# the loading screen is a bar alone.
loadscreen_art=
if [ -n "${python:-}" ]; then
    art="$inputs/loadscreen/loadscreen.bin"
    art_args=(--out "$(native_path "$art")" --game "$game")
    if [ -n "$data_dir" ]; then art_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/loadscreen_art.py")" "${art_args[@]}" ||
        generator_failed "loadscreen: setup lettering generator failed"
    if [ -f "$art" ]; then loadscreen_art=$art; fi
fi

# Frame is withdrawn from 1.0: no private area art or SAVE metadata is derived.

# Crisp battle art (DELTARUNE's chapters; UNDERTALE's buttons, hudart), generated from verified game files
# only (never committed). The shipping game needs it: if the script's tools (numpy, Pillow) don't import (the message
# names the import and the user site-packages Python looked in) or the derivation fails, the build stops
# (release_missing_derivation; CTRPORT_DERIVATION_OPTIONAL=1 lets a tools-only build go on with the base art).
# Publish the path only after successful generation, so a partial failure cannot package stale art.
crispart_dir=
crispart_why=
if [ -z "${python:-}" ]; then
    crispart_why="no Python"
elif ! crispart_check=$("${python[@]}" -X utf8 -I "$(native_path "$repo/tools/analysis/crispart_pack.py")" --check-tools 2>&1); then
    crispart_why="tools/analysis/crispart_pack.py can't import its tools ($(printf '%s\n' "$crispart_check" | tr -d '\r' | tail -n 1))"
else
    crispart_out="$inputs/crispart"
    crispart_args=(--game "$game" --out "$(native_path "$crispart_out")")
    if [ -n "$data_dir" ]; then crispart_args+=(--data "$(native_path "$data_dir")"); fi
    if "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/analysis/crispart_pack.py")" "${crispart_args[@]}"; then
        crispart_dir=$crispart_out
    else
        crispart_why="tools/analysis/crispart_pack.py failed (its output is above)"
    fi
fi
if [ -n "$crispart_why" ]; then
    release_missing_derivation "Crisp art" "$crispart_why" || exit 3
fi

# The half-resolution art prototype (halfart=point|box|balanced; tools/analysis/halfart_pack.py): the
# sprites listed in tools/analysis/halfart/<game>.txt (balanced: the frames <game>-balanced.txt lists, box filter) at half resolution, in romfs:/halfart/<game>.dthr, and the room plan
# below made for their new places. The lists hold hashes of the sprite names, matched against this data.win. The
# .pages file beside the patch holds the patched pages for the release builder's texture preparation on the PC
# (tools/release/builder/texcache.py). Exit 3: no game data; the build stops (the build asked for it).
halfart_remap=
halfart_file=
if [ -n "$halfart" ]; then
    if [ -z "${python:-}" ]; then
        echo "halfart=$halfart needs Python" >&2
        exit 1
    fi
    # UNDERTALE's release source has it (the builder's halfart setting); DELTARUNE's does not.
    if [ ! -f "$repo/tools/analysis/halfart_pack.py" ]; then
        echo "halfart=$halfart needs tools/analysis/halfart_pack.py (not in this source tree)" >&2
        exit 2
    fi
    ha_dir="$inputs/halfart"
    ha_list=$repo/tools/analysis/halfart/$game.txt
    ha_filter=$halfart
    case $halfart in balanced*) ha_list=$repo/tools/analysis/halfart/$game-$halfart.txt; ha_filter=box ;; esac
    ha_args=(--game "$game" --list "$(native_path "$ha_list")" --filter "$ha_filter"
             --out "$(native_path "$ha_dir/$game-$halfart.dthr")" --remap "$(native_path "$ha_dir/$game-$halfart.json")"
             --report "$(native_path "$ha_dir/$game-$halfart-report.json")" --pages "$(native_path "$ha_dir/$game-$halfart.pages")")
    if [ -n "$data_dir" ]; then ha_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/analysis/halfart_pack.py")" "${ha_args[@]}"
    halfart_file=$ha_dir/$game-$halfart.dthr
    halfart_remap=$ha_dir/$game-$halfart.json
fi

# The room plan: exit 3 means no game data or no record made for it.
roomplan_file=
roomplan_dir=
musahead_file=
if [ "$roomplan" = ON ] && [ -n "${python:-}" ]; then
    plan_out="$inputs/roomplan/$game.dtp"
    if [ "$game" = deltarune ]; then
        plan_out="$inputs/roomplan"
        rm -f "$plan_out"/*.dtp
    fi
    if [ -n "$halfart_remap" ]; then plan_out="$inputs/roomplan/$game-halfart$halfart.dtp"; fi
    # UNDERTALE New's plan has no boot rooms rule (build_plan.py BOOT_AHEAD_MODELS), so it gets a file of its own.
    if [ "$game" = undertale ] && [ "$target" = n3ds ]; then plan_out="${plan_out%.dtp}-n3ds.dtp"; fi
    plan_args=(--game "$game" --out "$(native_path "$plan_out")")
    if [ "$game" = undertale ]; then plan_args+=(--model "$target"); fi
    if [ "$game" = undertale ] && [ "${CTRPORT_MUSAHEAD_CONTROL:-0}" != 1 ]; then
        musahead_out="${plan_out%.dtp}-musahead_generated.h"
        plan_args+=(--battle-music-out "$(native_path "$musahead_out")")
    fi
    if [ -n "$data_dir" ]; then plan_args+=(--data "$(native_path "$data_dir")"); fi
    if [ -n "$halfart_remap" ]; then plan_args+=(--halfart "$(native_path "$halfart_remap")"); fi
    set +e
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/roomplan/build_plan.py")" "${plan_args[@]}"
    rc=$?
    set -e
    if [ "$rc" = 0 ] && [ "$game" = deltarune ]; then
        roomplan_dir=$plan_out
        # drresid: the fights' track plan (tools/roomplan/build_tracks.py), New 3DS only; exit 3 builds without one.
        if [ "$target" = n3ds ] && [ "$roomplan_rec" != ON ]; then
            track_args=(--out "$(native_path "$plan_out")")
            if [ -n "$data_dir" ]; then track_args+=(--data "$(native_path "$data_dir")"); fi
            # repacktest + repackplans: the tracks leave out the tiles repack draws from new tiles in its rooms
            # (build_tracks.py). Without repackplans they stay as they are (repacka: identity-exact).
            if [ -n "$repack_test" ] && [ "$repack_plans" = ON ]; then track_args+=(--repack "$(native_path "$repack_test")"); fi
            set +e
            "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/roomplan/build_tracks.py")" "${track_args[@]}"
            rc=$?
            set -e
            if [ "$rc" = 2 ]; then
                echo "Track plan: tools/roomplan/build_tracks.py failed" >&2
                exit 2
            fi
            rc=0
            # sharebuf: the objects whose surfaces share one buffer (tools/roomplan/build_sharebuf.py), for the exact
            # data.win their code was read on; exit 3 builds without a list (nothing shares).
            if [ "$sharebuf" = ON ]; then
                share_args=(--out "$(native_path "$plan_out")")
                if [ -n "$data_dir" ]; then share_args+=(--data "$(native_path "$data_dir")"); fi
                set +e
                "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/roomplan/build_sharebuf.py")" "${share_args[@]}"
                rc=$?
                set -e
                if [ "$rc" = 2 ]; then
                    echo "Shared surfaces: tools/roomplan/build_sharebuf.py failed" >&2
                    exit 2
                fi
                rc=0
            fi
        fi
    elif [ "$rc" = 0 ]; then
        roomplan_file=$plan_out  # CMake (msys) takes the POSIX path
        musahead_file=${musahead_out:-}
    elif [ "$rc" = 3 ]; then
        generator_failed "Room plan: none for this game data; building without one"
    else
        echo "Room plan: tools/roomplan/build_plan.py failed (exit $rc); roomplan=off builds without one" >&2
        exit "$rc"
    fi
fi

# The phase plan (phaseplan; tools/roomplan/build_phases.py): a long room's tiles in phases, from the committed phase
# records (tools/roomplan/phases/) resolved against the game data, one table per data.win with a record, in
# romfs:/roomplan/phases.dtph. Exit 3: no game data or no record for it; the build goes on without one. "roomplan=off"
# leaves it out too. DELTARUNE only. A file per target: a room's record may be for one model
# only (build_phases.py --model).
phaseplan_file=
if [ "$game" = deltarune ] && [ "$roomplan" = ON ] && [ -n "${python:-}" ]; then
    phase_out="$inputs/roomplan/phases-$target.dtph"
    phase_args=(--game "$game" --model "$target" --out "$(native_path "$phase_out")")
    if [ -n "$data_dir" ]; then phase_args+=(--data "$(native_path "$data_dir")"); fi
    # repacktest + repackplans: the phases leave out the tiles repack draws from new tiles in its rooms
    # (build_phases.py).
    if [ -n "$repack_test" ] && [ "$repack_plans" = ON ]; then phase_args+=(--repack "$(native_path "$repack_test")"); fi
    set +e
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/roomplan/build_phases.py")" "${phase_args[@]}"
    rc=$?
    set -e
    if [ "$rc" = 0 ]; then
        phaseplan_file=$phase_out
    elif [ "$rc" = 3 ]; then
        echo "Phase plan: none for this game data; building without one" >&2
    else
        echo "Phase plan: tools/roomplan/build_phases.py failed (exit $rc); roomplan=off builds without one" >&2
        exit "$rc"
    fi
fi

# The sound plan (UNDERTALE, utsfx; tools/roomplan/build_sfxplan.py): each scene's sounds, from the committed sound
# record made on this game data, copied into the sound cache at the room change. Exit 3: no game data or no record for
# it; the build goes on without one. "roomplan=off" leaves it out too.
sfxplan_file=
if [ "$roomplan" = ON ] && [ "$game" = undertale ] && [ -n "${python:-}" ]; then
    sfx_out="$inputs/roomplan/$game-sfx.dtp"
    sfx_args=()
    # UNDERTALE Old also gets the record's stream scenes, in a file of its own.
    if [ "$target" = o3ds ]; then
        sfx_out="$inputs/roomplan/$game-sfx-o3ds.dtp"
        sfx_args=(--streams)
    fi
    sfx_args+=(--out "$(native_path "$sfx_out")")
    if [ -n "$data_dir" ]; then sfx_args+=(--data "$(native_path "$data_dir")"); fi
    set +e
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/roomplan/build_sfxplan.py")" "${sfx_args[@]}"
    rc=$?
    set -e
    if [ "$rc" = 0 ]; then
        sfxplan_file=$sfx_out
    elif [ "$rc" = 3 ]; then
        generator_failed "Sound plan: none for this game data; building without one"
    else
        echo "Sound plan: tools/roomplan/build_sfxplan.py failed (exit $rc); roomplan=off builds without one" >&2
        exit "$rc"
    fi
fi

# UNDERTALE's game-step audio lengths, derived by the builder from the player's data.
audio_lengths_file=
if [ "$game" = undertale ] && [ -n "${python:-}" ] && [ -n "$data_size" ]; then
    audio_lengths_file="$inputs/audio-lengths/undertale.asl"
    audio_lengths_args=(--out "$(native_path "$audio_lengths_file")")
    if [ -n "$data_dir" ]; then audio_lengths_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -B -I "$(native_path "$repo/tools/audio/build_lengths.py")" "${audio_lengths_args[@]}"
fi

# Resolve the required UNDERTALE Magic sampling table. It and the scene tables below (the UNDERTALE layout files
# build.sh derives from the player's data) are private to this CMake tree, as is the composer pack below.
layout_kind=lab
if [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then layout_kind=release; fi
layout_dir="$build/layout/$layout_kind"
magic_table_file=
magic_arrows_file=
if [ "$game" = undertale ] && [ -n "${python:-}" ]; then
    magic_out="$layout_dir/$game.dtma"
    arrows_out="$layout_dir/$game.dtua"
    magic_args=(--spec "$(native_path "$repo/tools/layout/undertale-magic.json")"
                --out "$(native_path "$magic_out")"
                --arrows-out "$(native_path "$arrows_out")")
    if [ -n "$data_dir" ]; then magic_args+=(--data "$(native_path "$data_dir")"); fi
    set +e
    "${python[@]}" -X utf8 -B -I "$(native_path "$repo/tools/layout/build_magic.py")" "${magic_args[@]}"
    rc=$?
    set -e
    if [ "$rc" = 0 ]; then
        magic_table_file=$magic_out
        magic_arrows_file=$arrows_out
    else
        echo "Magic: tools/layout/build_magic.py failed (exit $rc)" >&2
        exit "$rc"
    fi
elif [ "$game" = undertale ]; then
    echo "Magic: Python is required to build the UNDERTALE sampling table" >&2
    exit 1
fi

# The scene table (UNDERTALE; tools/layout/build_scenes.py): the committed names-only spec
# (tools/layout/undertale-scenes.json) resolved against the player's data.win, as romfs:/layout/undertale.lst. Exit 3:
# no game data, or an every-room name this data.win lacks; the build goes on without (every battle Original).
layout_scenes_file=
compose_pack_file=
if [ "$game" = undertale ] && [ -n "${python:-}" ]; then
    scenes_out="$layout_dir/$game.lst"
    scenes_args=()
    if [ "$drawbase" = ON ]; then
        scenes_out="$layout_dir/$game-drawbase.lst"
        scenes_args+=(--extra-legacy-scenes "$(native_path "$repo/tools/layout/undertale-drawbase-scenes.json")")
    fi
    scenes_args+=(--out "$(native_path "$scenes_out")")
    # m0b: make this build's composer pack from the same spec and data (romfs:/layout/undertale.cpk).
    compose_pack_kind=lab
    if [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then compose_pack_kind=release; fi
    compose_pack_out="$build/compose/$compose_pack_kind/$game.cpk"
    if [ "$m0b" = ON ]; then rm -f "$compose_pack_out"; scenes_args+=(--compose-out "$(native_path "$compose_pack_out")"); fi
    if [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ] && [ "$m0b" = ON ]; then scenes_args+=(--release-pack); fi
    if [ "$publish" = ON ]; then
        scenes_args+=(--pack-cache-off "public publish build")
    elif [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        # Candidate/gate callers opt in with a private, trusted writer directory.
        if [ "${CTRPORT_RELEASE_PACK_CACHE_COLD:-0}" != 0 ]; then
            scenes_args+=(--pack-cache-off "cold release build")
        elif [ "$m0b" = ON ] && [ "$drawbase" = OFF ] && [ "$benchentry" = OFF ] && [ -z "$play_dir" ] &&
            [ "${CTRPORT_PLAYER_BUILD:-0}" != 1 ] && [ -n "${CTRPORT_RELEASE_PACK_CACHE_DIR:-}" ]; then
            scenes_args+=(--pack-cache-release --pack-cache-dir "$(native_path "$CTRPORT_RELEASE_PACK_CACHE_DIR")")
        else
            scenes_args+=(--pack-cache-off "release build")
        fi
    elif [ "$m0b" = ON ]; then
        if [ "${CTRPORT_CCACHE:-1}" = 0 ]; then
            scenes_args+=(--pack-cache-off "CTRPORT_CCACHE=0")
        elif [ -n "${CTRPORT_CCACHE_DIR:-}" ]; then
            scenes_args+=(--pack-cache-dir "$(native_path "${CTRPORT_CCACHE_DIR%/}-pack")")
        else
            scenes_args+=(--pack-cache-off "CTRPORT_CCACHE_DIR unset")
        fi
    fi
    if [ -n "$play_dir" ]; then scenes_args+=(--compose-dir "$(native_path "$play_dir")"); fi
    if [ "$benchentry" = ON ]; then scenes_args+=(--extra-compose-scenes "$(native_path "$repo/tools/layout/compose-lab/undertale-entrybench.json")"); fi
    if [ -n "$data_dir" ]; then scenes_args+=(--data "$(native_path "$data_dir")"); fi
    set +e
    (TIMEFORMAT='Composer scene step: %3R s wall'
     time CTRPORT_ARCHIVE_REBUILD="$archive_rebuild" \
         "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/layout/build_scenes.py")" "${scenes_args[@]}")
    rc=$?
    set -e
    if [ "$rc" = 0 ]; then
        layout_scenes_file=$scenes_out
        if [ "$m0b" = ON ] && [ -s "$compose_pack_out" ]; then compose_pack_file=$compose_pack_out; fi
    elif [ "$rc" = 3 ]; then
        generator_failed "Scene table: none for this game data; building without one (every battle Original)"
    else
        echo "Scene table: tools/layout/build_scenes.py failed (exit $rc)" >&2
        exit "$rc"
    fi
fi
if [ "$drawbase" = ON ] && [ -z "$layout_scenes_file" ]; then
    echo "ERROR: drawbase needs the resolved G255/G256 legacy scene table" >&2
    exit 2
fi
if [ "$drawcheck" = ON ] && [ "$game" = undertale ] && [ -z "$layout_scenes_file" ]; then
    echo "ERROR: drawcheck needs the resolved scene table with the release line's rows" >&2
    exit 2
fi

shopcentre_args=()
if [ "$play" = ON ] || [ "$playtest" = ON ]; then
    shopcentre_sites="$build/generated/ctr_shopcentre_sites.inc"
    shopcentre_data=${data_dir:-${CTRPORT_UNDERTALE_DATA:-}}
    if [ -z "$shopcentre_data" ] || [ ! -f "$shopcentre_data/data.win" ]; then
        echo 'Shop placement: play and playtest need data=<Undertale folder> or CTRPORT_UNDERTALE_DATA' >&2
        exit 2
    fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/layout/build_shopcentre.py")" \
        --data "$(native_path "$shopcentre_data/data.win")" --out "$(native_path "$shopcentre_sites")"
    shopcentre_args=(-DCTRPORT_SHOPCENTRE_SITES="$shopcentre_sites")
fi

# lever1 is an UNDERTALE word (refused above for DELTARUNE), and DELTARUNE's configure never reads it: passing it there
# raises CMake's unused-variable warning.
lever1_args=()
if [ "$game" = undertale ]; then lever1_args=(-DCTRPORT_LEVER1="$lever1"); fi

if [ "$audio_convert" = ON ]; then
    if [ -z "$data_dir" ] || [ -z "${python:-}" ]; then
        echo "audio-convert needs the player's data folder and the builder's Python" >&2
        exit 2
    fi
    audio_out="$inputs/audio-adpcm"
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/audio/prepare.py")" \
        --data "$(native_path "$data_dir")" --out "$(native_path "$audio_out")"
    audio_sd_out="$inputs/audio-sd/audio-adpcm"
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/audio/stage.py")" \
        --data "$(native_path "$data_dir")" --prepared "$(native_path "$audio_out")" \
        --out "$(native_path "$audio_sd_out")"
    echo "ADPCM assets staged at $audio_sd_out; game adapter selection remains disabled"
fi

openh264_warn() {
    {
        echo
        echo "WARNING: ${1:-building} WITHOUT openh264: tools/deps/openh264/build.sh failed (see above)."
        echo "WARNING: The intro videos then have no pictures without the New 3DS's hardware decoder."
        echo "WARNING: openh264=off builds without it and without this warning."
        echo
    } >&2
}
# UNDERTALE plays no videos.
if [ "$game" = undertale ]; then
    openh264=OFF
fi
if [ "$openh264" = ON ] && ! bash "$repo/tools/deps/openh264/build.sh"; then
    openh264_skip=1
    openh264_warn
    if [ -n "${CTRPORT_RELEASE_SOURCE_URL:-}" ]; then
        echo "The video decoder could not be built. Try again, or turn off intro videos in the builder." >&2
        exit 1
    fi
fi

# Only DR New has the compact chapter guard; Old keeps the qualified no-guard runtime.
if [ "$game" = deltarune ]; then
    if [ "$target" = n3ds ]; then
        chapter_args=(--out "$(native_path "$build/romfs/chapters.txt")")
        if [ -n "$data_dir" ]; then chapter_args+=(--data "$(native_path "$data_dir")"); fi
        "${python[@]}" -X utf8 "$repo/tools/aot/chapter_manifest.py" "${chapter_args[@]}"
    else
        rm -f "$build/romfs/chapters.txt"
    fi
fi

# The compiler cache (tools/buildcache/compile_cache.py): every C compile goes through it unless
# CTRPORT_CCACHE=0. Shared by every worktree of the repository, in <main checkout>/scratch/ccache unless
# $CTRPORT_CCACHE_DIR says otherwise. Reuse the already qualified interpreter.
launcher=
cache_note=
if [ "${CTRPORT_CCACHE:-1}" != 0 ]; then
    cc_python=$("${python[@]}" -X utf8 -c 'import sys; print(sys.executable)' | tr -d '\r')
    if command -v cygpath > /dev/null 2>&1; then cc_python=$(cygpath -u "$cc_python"); fi
    if [ -n "$cc_python" ]; then
        cache_dir=${CTRPORT_CCACHE_DIR:-}
        if [ -z "$cache_dir" ]; then
            # The main checkout is the parent of the repository's common .git, which every worktree shares.
            # Without a .git of its own (a source zip, even one unpacked inside a checkout) this tree keeps its own
            # cache; so does a checkout git can't read, or a machine with no git. Neither stops the build.
            main_checkout=$repo
            if [ -e "$repo/.git" ] || [ -L "$repo/.git" ]; then
                common=$(git -C "$repo" rev-parse --path-format=absolute --git-common-dir 2> /dev/null | tr -d '
') || common=
                if [ "${common##*/}" = .git ]; then main_checkout=${common%/.git}; fi
            fi
            cache_dir="$main_checkout/scratch/ccache"
            # Said, never silent, before the build and again after it: a build of a source export
            # lands here when CTRPORT_CCACHE_DIR was lost on the way, and then every compile misses. Git Bash drops
            # environment variables when it starts devkitPro's Bash; the development launcher forwards them.
            # The launcher stays outside the release source inputs, so it is not referenced by path here.
            # Release input discovery treats named scripts as dependencies.
            if [ "$main_checkout" = "$repo" ] && [ ! -d "$repo/.git" ]; then
                cache_note="compile cache: CTRPORT_CCACHE_DIR is unset and this tree is not a git checkout, so it uses a local cache in $(native_path "$cache_dir"), empty on the first build. For a shared cache, set CTRPORT_CCACHE_DIR in the devkitPro shell before invoking this script."
                echo "$cache_note" >&2
            fi
        fi
        mkdir -p "$cache_dir"
        launcher="$cc_python;-X;utf8;-I;-S;$(native_path "$repo/tools/buildcache/compile_cache.py");--cache-dir=$(native_path "$cache_dir")"
        export CTRPORT_CCACHE_LOG="$(native_path "$build")/compile_cache.log"
    else
        echo "compile cache: no Python 3.11 or later found (tried python3, python and py -3); building uncached" >&2
    fi
fi

# The launcher dispatcher (platform/3ds/launch_dispatch.cmake) runs each compile's whole launcher chain in one
# Python process; CTRPORT_LAUNCH_DISPATCH=OFF starts every launcher as its own process, as before. Set on every
# configure, so an OFF build never sticks. Its log times each compile (summary printed after the build).
# ON by default for both games, where its identity is proven (docs/building-cia.md).
launch_dispatch=${CTRPORT_LAUNCH_DISPATCH:-ON}
export CTRPORT_LAUNCH_DISPATCH_LOG="$(native_path "$build")/launch_dispatch.log"

# CTRPORT_FILE_PREFIX_MAP=OFF builds with the checkout's absolute paths (CMakeLists.txt); unset keeps the build
# directory's setting, ON by default.
prefix_map=()
if [ -n "${CTRPORT_FILE_PREFIX_MAP:-}" ]; then prefix_map=(-DCTRPORT_FILE_PREFIX_MAP="$CTRPORT_FILE_PREFIX_MAP"); fi
# The builder's archive step (tools/release/builder/arwrap.py, set by the builder only): ar and ranlib run in a private
# folder and the finished archive is moved into place (ar can fail to create its temporary file beside
# an archive). The archive bytes are the same; unset, CMake's own rules apply.
archive_rules=()
if [ -n "${CTRPORT_ARCHIVE_WRAPPER:-}" ]; then
    archive_step="\"$python_executable\" -X utf8 -I \"$(native_path "$CTRPORT_ARCHIVE_WRAPPER")\""
    for lang in C ASM; do
        archive_rules+=("-DCMAKE_${lang}_ARCHIVE_CREATE=$archive_step create <CMAKE_AR> qc <TARGET> <LINK_FLAGS> <OBJECTS>"
                        "-DCMAKE_${lang}_ARCHIVE_APPEND=$archive_step append <CMAKE_AR> q <TARGET> <LINK_FLAGS> <OBJECTS>"
                        "-DCMAKE_${lang}_ARCHIVE_FINISH=$archive_step finish <CMAKE_RANLIB> <TARGET>")
    done
fi
gog_compat=OFF
if [ "$game" = undertale ]; then
    gog_args=(--build-flag)
    if [ -n "$data_dir" ]; then gog_args+=(--data "$(native_path "$data_dir")"); fi
    gog_compat=$("${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/gog_smart.py")" "${gog_args[@]}" | tr -d '\r')
fi

if [ "$flowcode" = ON ]; then
    if [ "$game" != deltarune ] || [ "$target" != n3ds ] || [ "$roomplan_rec" = ON ]; then
        echo "flowcode=lazy requires normal DELTARUNE New (no recorder)" >&2; exit 2
    fi
    if [ -z "$flowcode_plan" ]; then
        flowcode_plan="$inputs/roomplan/chapter5-flowcode.bin"
        flowcode_args=(--record "$(native_path "$repo/tools/roomplan/records/deltarune-steam-0.0.253-chapter5.json")" --record "$(native_path "$repo/tools/roomplan/flowcode-records/chapter5-flowery.json")" --record "$(native_path "$repo/tools/roomplan/flowcode-records/chapter5-dr44.json")" --out "$(native_path "$flowcode_plan")")
        if [ -n "$data_dir" ]; then flowcode_args+=(--data "$(native_path "$data_dir")"); fi
        "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/roomplan/build_flowcode.py")" "${flowcode_args[@]}"
    fi
    # MSYS CMake needs its own absolute path, including for a native Windows
    # flowcode-plan path supplied by a detached Python driver.
    if command -v cygpath > /dev/null 2>&1; then flowcode_plan=$(cygpath -au "$flowcode_plan"); fi
    if [ ! -f "$flowcode_plan" ]; then echo "Flowcode plan not found: $flowcode_plan" >&2; exit 2; fi
fi

ut_probe_cmake=()
if [ "$game" = undertale ]; then
    ut_probe_cmake=(-DCTRPORT_UTFADE_PROBE="$utfadeprobe" -DCTRPORT_BS_PLACESWITCH="$bsplace")
fi

# Worktrees discover the local checkout through Git; the local launcher supplies it for detached source exports.
# The local checkout's helper takes precedence over this tree's copy. Public kits have no local state.
build_jobs=
if [[ "$OSTYPE" == msys* || "$OSTYPE" == cygwin* ]]; then
    local_build_root=${CTRBUILD_LOCAL_ROOT:-}
    if [ -z "$local_build_root" ] && [ -e "$repo/.git" ]; then
        if build_common=$(env -u GIT_DIR -u GIT_WORK_TREE -u GIT_COMMON_DIR -u GIT_INDEX_FILE \
            git -C "$repo" rev-parse --path-format=absolute --git-common-dir 2>/dev/null); then
            build_common=${build_common%$'\r'}
            workspace=${build_common%/*}
        fi
    fi
    local_paths="${local_build_root:-${workspace:-$repo}}/platform/3ds/local-build.paths"
    if [ ! -f "$local_paths" ]; then
        local_paths="$here/local-build.paths"
    fi
    if [ -f "$local_paths" ]; then
        read -r slot_helper_rel slot_state_rel < "$local_paths"
        if [ -z "$local_build_root" ] && [ -n "${workspace:-}" ] && [ -f "$workspace/$slot_state_rel/build-slots.txt" ]; then
            local_build_root=$workspace
        fi
    fi
    if [ -n "$local_build_root" ] && [ -f "$local_paths" ]; then
        slot_helper="$local_build_root/$slot_helper_rel"
        if [ ! -f "$slot_helper" ]; then slot_helper="$repo/$slot_helper_rel"; fi
        echo "Local build slot helper: $(native_path "$slot_helper") sha256 $(sha256sum < "$slot_helper" | cut -c1-64)"
        # $$ names an MSYS PID. The Python launcher can introduce a different
        # native parent, so read the build shell's WINPID explicitly.
        win_pid=$(ps -p "$$" | awk 'NR == 2 { print $4 }')
        if [[ ! "$win_pid" =~ ^[1-9][0-9]*$ ]]; then
            echo 'ERROR: cannot determine the Windows build shell PID' >&2
            exit 2
        fi
        local_build_slot=("${python[@]}" -X utf8 -I -B "$(native_path "$slot_helper")"
                          "$(native_path "$local_build_root/$slot_state_rel")")
        build_pid=$win_pid
        build_jobs=$(CTRBUILD_SLOT_OUTPUT="$(native_path "$build")" "${local_build_slot[@]}" acquire "$build_pid")
        if [[ ! "$build_jobs" =~ ^[1-9][0-9]*$ ]]; then
            echo 'ERROR: local build admission returned an invalid job count' >&2
            exit 2
        fi
        echo "Local build acquired a configure/build slot (-j$build_jobs) from $(native_path "$slot_helper")."
    else
        echo 'Local build admission: off (no local build ledger: a public copy, a remote build, or an export without CTRBUILD_LOCAL_ROOT) [EXPECTED]'
    fi
fi

cmake -S "$here" -B "$build" -G "Unix Makefiles" \
    -DCMAKE_INTERMEDIATE_DIR_STRATEGY=FULL \
    ${prefix_map[@]+"${prefix_map[@]}"} \
    ${release_source[@]+"${release_source[@]}"} -DCTRPORT_PUBLISH="$publish" -DCTRPORT_PUBLISH_HOME="$publish_home" \
    -DCTRPORT_REBUILD_IDENTITY="$rebuild_identity" -DCTRPORT_SMDH_RELEASE_LABEL="$smdh_release_label" \
    -DCTRPORT_PUBLISH_SFX_PACK="$publish_sfx_pack" \
    -DCTRPORT_STOREPACK_BOOT="$storepackboot" \
    ${archive_rules[@]+"${archive_rules[@]}"} \
    -DCTRPORT_PYTHON_EXECUTABLE="$python_executable" \
    -DCMAKE_C_COMPILER_LAUNCHER="$launcher" \
    -DCTRPORT_COMPILE_CACHE_LAUNCHER="$launcher" \
    -DCTRPORT_LAUNCH_DISPATCH="$launch_dispatch" \
    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/3DS.cmake" \
    -DCMAKE_BUILD_TYPE="$config" \
    -DCTRPORT_FLOWCODE="$flowcode" -DCTRPORT_FLOWCODE_PLAN="$flowcode_plan" \
    -DCTRPORT_GAME="$game" \
    -DCTRPORT_GOG_COMPAT="$gog_compat" \
    -DCTRPORT_DATA_SIZE="$data_size" \
    -DCTRPORT_TOUCH_ORIGINAL_TABLE:BOOL="$touch_original_table" \
    -DCTRPORT_TARGET="$target" \
    -DCTRPORT_PROFILE="$profile" \
    -DCTRPORT_DEBUG_RECORD_FAIL_AFTER="$record_fail_after" \
    -DCTRPORT_SLOT_DIAGNOSTICS="$slotdiag" \
    -DCTRPORT_LET_GAME_END="$gameend" \
    -DCTRPORT_STATE_DUMP_FRAME="$statedump" \
    -DCTRPORT_AUDIO_CAPTURE="$audiocap" \
    -DCTRPORT_AUDIO_PCM_HASH="$pcmhash" \
    -DCTRPORT_LOADAUDIO_CONTROL="$loadaudio_control" \
    -DCTRPORT_AUDIO_METRICS="$audiometrics" \
    -DCTRPORT_ADPCM_PROBE="$adpcmprobe" \
    -DCTRPORT_ADPCM_SFX="$adpcmsfx" \
    -DCTRPORT_ADPCM_MUSIC="$adpcmmusic" \
    -DCTRPORT_ADPCM_TEST_UNKNOWN_MTIME="$adpcmtestmtime" \
    -DCTRPORT_ADPCM_SFXPACK="$adpcmpack" \
    -DCTRPORT_ADPCM_FAULT="$adpcmfault" \
    -DCTRPORT_SURFACE_CENSUS="$surfcensus" -DCTRPORT_VRAM_CENSUS="$vramcensus" -DCTRPORT_SCISSOR_CENSUS="$scissorcensus" \
    -DCTRPORT_STACKPEAK="$stackpeak" \
    -DCTRPORT_TEXTFIT_LOG="$textfit" \
    -DCTRPORT_OFFDRAW="$offdraw" \
    -DCTRPORT_HALF_CENSUS="$halfcensus" -DCTRPORT_HALFART_FILE="$halfart_file" \
    -DCTRPORT_M0B="$m0b" -DCTRPORT_M0REC="$m0rec" -DCTRPORT_M0B_DUAL="$m0bdual" -DCTRPORT_M0B_PACK_FILE="$compose_pack_file" \
    -DCTRPORT_DRAWPATH="$drawpath" -DCTRPORT_TWOCAM="$twocam" \
    -DCTRPORT_REND2_TIMING="$rend2timing" \
    "${lever1_args[@]}" \
    -DCTRPORT_FLUSHCUT="$flushcut" \
    -DCTRPORT_LISTFLUSH="$listflush" \
    -DCTRPORT_PLAY="$play" -DCTRPORT_PLAY_TEST="$playtest" -DCTRPORT_SMDH_SHOP_TEST="$shoptest" "${shopcentre_args[@]}" \
    -DCTRPORT_DRAWCHECK="$drawcheck" \
    -DCTRPORT_PKLIN_DIAG="$pklindiag" -DCTRPORT_PKLIN_STRESS="$pklinstress" \
    -DCTRPORT_NATSURF6_WIDE="$natsurf6wide" \
    -DCTRPORT_KNIGHTNEW_HISTORY="$knightnew_history" \
    -DCTRPORT_GPU_KICK="$gpu_kick" -DCTRPORT_GPU_KICK_MODE="$gpu_kick_mode" -DCTRPORT_GPU_KICK_TRACE="$gpu_kick_trace" \
    -DCTRPORT_KNIGHTGPU_TEXENV="$knightgpu_texenv" \
    -DCTRPORT_KNIGHTGPU_COMPACT="$knightgpu_compact" -DCTRPORT_KNIGHTGPU_COMPACT_FORCE="$knightgpu_compact_force" \
    -DCTRPORT_SHAREBUF="$sharebuf" -DCTRPORT_SHAREBUF_TEST="$sharebuf_test" -DCTRPORT_SHAREBUF_FULLTEST="$sharebuf_fulltest" -DCTRPORT_SHAREBUF_G2="$sharebuf_g2" \
    -DCTRPORT_KNIGHTGPU_DSPE="$knightgpu_dspe" \
    -DCTRPORT_REPACK_TEST_DIR="$repack_test" \
    -DCTRPORT_HEAP_PROFILE="$heap" \
    -DCTRPORT_MEMORY_CAP_KB="$memcap" \
    -DCTRPORT_DR_OLD_CIA80_TILES="$cia80" \
    -DCTRPORT_AOT_DIR="$aot_dir" \
    -DCTRPORT_MAGIC_TABLE_FILE="$magic_table_file" \
    -DCTRPORT_MAGIC_ARROWS_FILE="$magic_arrows_file" \
    -DCTRPORT_PIXGRID_RUNS="$pixgrid_runs" \
    -DCTRPORT_LOADSCREEN_ART="$loadscreen_art" \
    -DCTRPORT_CRISPART_DIR="$crispart_dir" \
    -DCTRPORT_AOT_STRESS="$aot_stress" \
    -DCTRPORT_VIDEO_OPENH264="$openh264" \
    -DCTRPORT_REACH_GATE="$reachgate" \
    -DCTRPORT_PLAYER_SHOTS="$shots" -DCTRPORT_ROSALINA_PROBE="$rosaprobe" -DCTRPORT_ROSALOW_TEST="$rosalow" \
    ${ut_probe_cmake[@]+"${ut_probe_cmake[@]}"} \
    -DCTRPORT_LABCRASH="$labcrash" -DCTRPORT_BUBBLE_CHECK="$bubblecheck" -DCTRPORT_TOUCH_TEST="$touchtest" \
    -DCTRPORT_ROOMSTALL="$roomstall" \
    -DCTRPORT_BOOTFAST="$bootfast" \
    -DCTRPORT_TOUCH_QUEUE="$touchqueue" \
    -DCTRPORT_TOUCH_NAME_TRACE="$nametrace" \
    -DCTRPORT_PACER_OBSERVE="$pacer_observe" -DCTRPORT_PACER_R2R3A="$pacer_rule" \
    -DCTRPORT_PACER_CSV_DIAG="$pacer_csv_diag" \
    -DCTRPORT_ROOMPLAN_FILE="$roomplan_file" -DCTRPORT_SFXPLAN_FILE="$sfxplan_file" -DCTRPORT_LAYOUT_SCENES_FILE="$layout_scenes_file" -DCTRPORT_PHASEPLAN_FILE="$phaseplan_file" -DCTRPORT_ROOMPLAN_DIR="$roomplan_dir" -DCTRPORT_ROOMPLAN_RECORDER="$roomplan_rec" \
    -DCTRPORT_MUSAHEAD_FILE="$musahead_file" \
    -DCTRPORT_AUDHANDLE_LENGTHS_FILE="$audio_lengths_file" \
    -DCTRPORT_PLAIN_S="$plain_s" \
    "${dr_link[@]}" \
    -DCTRPORT_SPIKEREC="$spikerec" -DCTRPORT_TITANDIAG="$titandiag" -DCTRPORT_FREEWINS="$freewins" \
    -DCTRPORT_FALLSCAN="$fallscan" -DCTRPORT_FIGHTGAL="$fightgal" \
    -DCTRPORT_PANEL_TRACE="$paneltrace" \
    -DCTRPORT_UTTC_MODE="$uttc_mode" -DCTRPORT_DPRANK_MODE="$dprank_mode" \
    -DCTRPORT_BENCHFIX_PROBE="$bfprobe" -DCTRPORT_PACER_ARENA_LOG="$arenalog" -DCTRPORT_FRAMETRACE="$frametrace" -DCTRPORT_ASG_PROBE="$asgprobe" -DCTRPORT_FLOWSTREAM_DIAG="$flowdiag" -DCTRPORT_DRAWBASE_PMU="$drawbasepmu" -DCTRPORT_STEP_BENCH="$stepbench" \
    -DCTRPORT_BENCH_ADOPT="$benchadopt" \
    -DCTRPORT_UTA_SHADOW="$utashadow" \
    -DCTRPORT_EXITTRAIL="$exittrail" -DCTRPORT_BALLAST="$ballast" -DCTRPORT_SAVEWARN_TEST="$savefail" -DCTRPORT_STALECARRY_PROBE="$stalecarry" -DCTRPORT_WRITERFRONT_MODE="$writerfront" -DCTRPORT_STRIPFRONT_MODE="$stripfront" -DCTRPORT_ASGSTEP_MODE="$asgstep" -DCTRPORT_G95BURST_MODE="$g95burst" -DCTRPORT_HGSKIP_MODE="$hgskip" \
    -DCTRPORT_SUBSTRCURSOR_STATS="$substrcursorstats" \
    -DCTRPORT_DIMLIGHT_DIAG="$dimlightdiag" \
    -DCTRPORT_FLOWERHW_TPROF="$towerprof" -DCTRPORT_FLOWERHW_FORCE="$towerforce" \
    -DCTRPORT_FLOWERHW_L2="$ppl2" -DCTRPORT_FLOWERHW_PPFORCE="$ppforce" \
    "${input_cmake[@]}" \
    -DCTRPORT_TYPED_CENSUS="$typed_census" -DCTRPORT_TYPED_FRAMELOG="$typed_framelog" -DCTRPORT_SPDCOUNT="$spdcount" \
    -DCTRPORT_TYPED_AOT="$typed" -DCTRPORT_TYPED_STATS="$typed_stats" -DCTRPORT_TYPED_STRESS="$typed_stress" \
    ${aot_region:+-DCTRPORT_AOT_REGION_MB="$aot_region"}
if [ -n "$launcher" ]; then
    : > "$build/compile_cache.log"
fi
: > "$build/launch_dispatch.log"
# The renderer's per-font and per-item Smart smoothing verdicts, worked out from the game data here instead of at each
# font's or item's first draw on the console (tools/aot/fontverdict.py, tools/aot/itemverdict.py):
# romfs/fonts/<data.win folder>.dtfv and .dtiv. Without game data or Python the console analyses them itself, as before.
if [ -n "${python:-}" ]; then
    echo "Builder phase: Preparing graphics"
    font_args=(--game "$game" --target "$target" --romfs "$(native_path "$build/romfs")" "${derived_cache_args[@]}")
    if [ -n "$data_dir" ]; then font_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 "${derived_python[@]}" "$(native_path "$repo/tools/aot/fontverdict.py")" "${font_args[@]}" || {
        echo "Could not prepare graphics. Check the build log." >&2
        exit 1
    }
fi
# The options menu's Credits page (source/ctr_legal.c): the game's own credits, read from the player's data, then this
# port's (docs/release/credits-port.txt), in romfs/credits.txt (tools/aot/credits.py). Without game data or Python the
# page has this port's credits only, or none.
if [ -n "${python:-}" ]; then
    credits_args=(--game "$game" --romfs "$(native_path "$build/romfs")")
    if [ -n "$data_dir" ]; then credits_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/credits.py")" "${credits_args[@]}" ||
        generator_failed "credits: tools/aot/credits.py failed"
fi
# Crisp text's glyph pack (source/z_smalltext.c): the derived native glyphs of the player's fonts
# (tools/aot/stpack.py, plain Python, so the release builder makes it too; byte-identical to the numpy reference
# tools/analysis/smalltext_pack.py) in romfs/fonts/<data.win folder>.dtst. The runtime reads it only when a Crisp key is
# on. UNDERTALE and DELTARUNE New builds make it by default ("smalltext=off" leaves it out; DELTARUNE New reads one pack
# per chapter, z_smalltext_dr.c); DELTARUNE Old, which has no Crisp text code, only with the word "smalltext".
# UNDERTALE's also gets the options menu's Smoothing data beside it (<folder>.dtsm: the Crisp soul, the sprites Bones and
# Numbers keep sharp, the Custom page's previews; tools/aot/stmenu.py). Without it any pack left from an earlier build
# is removed. The program is the same either way; only the RomFS
# differs, so bench_scenes.txt (a dependency of the package) is touched to repackage it when the packs change.
if [ -z "$smalltext" ]; then
    if [ "$game" = undertale ] || [ "$target" = n3ds ]; then smalltext=ON; else smalltext=OFF; fi
fi
st_packs=$(ls "$build/romfs/fonts/"*.dts[tmb] 2>/dev/null || true)
if [ "$smalltext" = ON ] && [ -n "${python:-}" ]; then
    st_args=(--game "$game" --romfs "$(native_path "$build/romfs")")
    if [ -n "$data_dir" ]; then st_args+=(--data "$(native_path "$data_dir")"); fi
    st_before=$( (cat "$build/romfs/fonts/"*.dts[tmb] 2>/dev/null || true) | cksum)
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/stpack.py")" "${st_args[@]}" ||
        generator_failed "smalltext: tools/aot/stpack.py failed"
    if [ "$st_before" != "$( (cat "$build/romfs/fonts/"*.dts[tmb] 2>/dev/null || true) | cksum)" ]; then
        touch "$build/romfs/bench_scenes.txt"
    fi
elif [ -n "$st_packs" ]; then
    rm -f "$build/romfs/fonts/"*.dts[tmb]
    touch "$build/romfs/bench_scenes.txt"
fi
# The early destroy of bullets past the view (source/z_offkill.c, UNDERTALE only): the objects the PC code proves are
# done with once they leave the view, resolved by name against the player's data (tools/aot/offkill.py), in
# romfs/offkill.bin. Without game data or Python there is no file and the runtime destroys nothing early.
if [ "$game" = undertale ] && [ -n "${python:-}" ]; then
    offkill_args=(--game "$game" --romfs "$(native_path "$build/romfs")")
    if [ -n "$data_dir" ]; then offkill_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/offkill.py")" "${offkill_args[@]}" ||
        generator_failed "offkill: tools/aot/offkill.py failed"
fi
# The dialogue script's case table (source/z_textcase.c, UNDERTALE Old only): its switch's constants sorted, with each
# case's address, from the player's data (tools/aot/textcase.py), in romfs/textcase.bin. Without game data or Python
# there is no file and the script's switch runs its compare chain as before.
if [ "$game" = undertale ] && [ "$target" = o3ds ] && [ -n "${python:-}" ]; then
    textcase_args=(--game "$game" --romfs "$(native_path "$build/romfs")")
    if [ -n "$data_dir" ]; then textcase_args+=(--data "$(native_path "$data_dir")"); fi
    "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/aot/textcase.py")" "${textcase_args[@]}" ||
        generator_failed "textcase: tools/aot/textcase.py failed"
fi
# A milestone link-only arm needs the same configuration and slot, but no 3DSX or CIA.
if [ "$link_only" = 1 ]; then
    # A reused build directory may still contain packages from the previous link.
    rm -f "$build"/*.3dsx "$build"/*.cia
    echo "Builder phase: Linking"
    cmake --build "$build" -j "${build_jobs:-$(nproc)}" --target ctrport
    echo "LINK ONLY PASS $build"
    exit 0
fi

# Every RomFS producer has finished. Repackage both formats even when a file was removed or was
# generated after CMake configured (fonts, chapter selection and room plans).
cmake -E touch "$build/romfs-content.stamp"
echo "Builder phase: Compiling"
cmake --build "$build" -j "${build_jobs:-$(nproc)}" --target ctrport_packages
if [ "$publish" = ON ]; then
    "${python[@]}" -X utf8 -I "$publish_checker" verify-build "${publish_args[@]}" \
        --tools "$(native_path "$DEVKITPRO/tools/bin")"
fi
if [ -n "$launcher" ]; then
    "$cc_python" -X utf8 -I -S "$(native_path "$repo/tools/buildcache/compile_cache.py")" --summary "$(native_path "$build")/compile_cache.log"
    # Again after the totals, so the private cache isn't lost in the build output.
    if [ -n "$cache_note" ]; then echo "$cache_note" >&2; fi
fi
if [ -s "$build/launch_dispatch.log" ]; then
    "${python[@]}" -X utf8 -I -S "$(native_path "$repo/tools/buildcache/launch_dispatch.py")" --summary "$(native_path "$build")/launch_dispatch.log"
fi

package_stem=$(<"$build/package-stem.txt")
# The build receipt: with CTRPORT_BUILD_RECEIPT=1, tools/release/build_receipt.py (standard
# library only) writes <package>.receipt.json beside each package for downstream verification, here
# while this invocation still holds the build directory. It binds the bytes
# (sha256) to the source commit, whether the tree was clean, the words, and the digest of every file of generated/,
# romfs/ and the AOT folder. A drawcheck twin also sets CTRPORT_BUILD_RECEIPT_PACKAGE=steam/old (the package it
# mirrors). A requested receipt that cannot be written stops the build: a release without one cannot be graded, and
# that must not pass unseen.
if [ "${CTRPORT_BUILD_RECEIPT:-}" = 1 ]; then
    receipt_fail() { echo "ERROR: build receipt: $*" >&2; exit 1; }
    [ -n "${python:-}" ] || receipt_fail "no Python found"
    [ -n "$aot_dir" ] && [ -z "$aot_skip" ] || receipt_fail "no AOT folder (${aot_skip:-not an aot build}): the receipt needs its inputs"
    receipt_join=$(IFS=+; printf '%s' "${receipt_words[*]}")
    for receipt_pkg in "$build/$package_stem.3dsx" "$build/$package_stem.cia"; do
        [ -f "$receipt_pkg" ] || continue
        receipt_args=("$(native_path "$receipt_pkg")" --build-dir "$(native_path "$build")"
                      --aot "$(native_path "$aot_dir")" --tree "$(native_path "$repo")" --words "$receipt_join")
        if [ -n "${CTRPORT_BUILD_RECEIPT_PACKAGE:-}" ]; then
            receipt_args+=(--package "$CTRPORT_BUILD_RECEIPT_PACKAGE")
        fi
        if [ -n "$musahead_file" ]; then
            receipt_args+=(--battle-music "$(native_path "$musahead_file.json")")
        fi
        "${python[@]}" -X utf8 -I "$(native_path "$repo/tools/release/build_receipt.py")" "${receipt_args[@]}" ||
            receipt_fail "tools/release/build_receipt.py failed for $receipt_pkg"
    done
fi
echo "built $build/$package_stem.3dsx${aot_dir:+ (with AOT from $aot_dir)}${aot_skip:+ (WITHOUT AOT)}"
if [ -f "$build/$package_stem.cia" ]; then
    echo "built $build/$package_stem.cia"
fi
if [ -n "$aot_skip" ]; then
    aot_warn built
fi
if [ -n "$openh264_skip" ]; then
    openh264_warn built
fi

if [ "$cia80" = ON ]; then
    echo "CIA80 palette/tiles: install the .cia; use the ordinary build for HBL."
fi
