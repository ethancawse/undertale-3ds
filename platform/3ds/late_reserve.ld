/* Late sections and their fixed reserves, added to devkitARM's 3dsx.ld (CMakeLists.txt links with a copy of 3dsx.specs
   that reads this script first; ld then inserts each SECTIONS block where its INSERT says).

   Why: new code goes after the hot region so that the warm text keeps its addresses. Before
   this script, late code simply grew into the code segment's page padding, and the first change to outgrow the padding
   moved .rodata, .data and .bss by a page. Each segment now ends with a reserve of whole 4 KiB pages, so the next
   segment starts at a fixed distance from the frozen late sections, and late code, constants and data can grow by the
   reserve without moving anything that existed before (docs/3ds-hardware.md, "A fixed reserve after the late
   sections").

   Contract for a feature's late additions (<name> is the feature's name):
     code       __attribute__((noinline, section(".text.late.<name>")))
     constants  __attribute__((section(".rodata.late.<name>")))      (log formats: static const char arrays)
     data       __attribute__((section(".data.late.<name>")))        (initialised and writable; rarely needed)
     statics    __attribute__((section(".bss.late.<name>")))         (zero-initialised; after .bss, no reserve needed)
   Then append one line per kind to the lists below, at the end. Appending never moves what is
   already there; the catch-all after each list (SORT_BY_NAME) only holds names not listed yet, which sort by name and
   so can move each other. This script is read before 3dsx.ld, so its patterns take these sections before 3dsx.ld's
   .text.*, .rodata.*, .data.* and .bss.* do.

   The frozen sections (.fatalflush, .vidfix, .heapfrag, .heapfrag_rodata) are listed in the order the linker placed
   them as orphans before the reserve existed (main 714417c9), so they keep their addresses. Don't add to them: the
   reserves are measured from their end, so growing one moves the next segment again. tools/analysis/check_layout.py
   compares a candidate ELF with its base and reports moves and the reserve left.

   UNDERTALE's retired AAC slots (aacout.cmake) are also available, at 0 B extra RAM. New inputs use
   .aacout.text.<name> (code or constants, never writable) or .aacout.rodata.<name> (constants only).
   Append the exact input name at the end of aacout_text_inputs or aacout_rodata_inputs in aacout.cmake;
   do not also add it to the ordinary lists below. Unlisted inputs and invalid flags fail the link. Slot ends
   stay fixed; the padding shrinks. Every earlier input keeps its address and size. Do not move existing late
   constants: a vacated fixed hole is not additional contiguous late-text tail. DELTARUNE keeps its AAC decoder
   and never uses these slots. */

SECTIONS
{
  /* ===== Code: frozen late sections, then each feature's late code, then the reserve up to the .rodata page. ===== */
  .fatalflush : { *(.fatalflush) }
  .vidfix : { *(.vidfix) }
  .heapfrag : { *(.heapfrag) }
  /* Each late section starts at the location counter (". :"), not at it rounded up to its strictest input's
     alignment: one 8-aligned input (a double literal) would otherwise move every earlier late function on a
     target whose late code starts 4 mod 8 (DELTARUNE o3DS, 0x308ffc). The 8-aligned input is padded where it lands
     (docs/3ds-hardware.md, "A 2**3 late input section used to shift every late function by +4 B"). */
  .late.text . :
  {
    __late_text_start = ABSOLUTE(.);
    /* Features (append only): */
    *(.text.late.minigames)
    *(.text.late.smartbatch)
    *(.text.late.benchromfs)
    *(.text.late.pmengine)
    *(.text.late.sandbox)
    /* relprep's code (the Legal page viewer, ctr_legal.c's drawViewer and updateLegal, and CtrLegal_mountSelf) is
       cold and its size follows the release source URL (set by the builder's release profile), so it
       sits at the end of late text (after cdbox, below): a URL change then moves no other code. In its old place, the
       smallest pad (0-31 B) that keeps every later late function on its reference-layout cache-line phase: CMake
       substitutes RELPREP_TEXT_PHASE, the address mod 32 that followed relprep there for this game and model. */
    __relprep_text_gap_start = ABSOLUTE(.);
    . += ((/* RELPREP_TEXT_PHASE */ 0 - __relprep_text_gap_start) & 31);
    __relprep_text_gap_end = ABSOLUTE(.);
    /* RELPREP_ROMFS_text */
    *(.text.late.loadtime)
    /* H1 hole (UNDERTALE Old only): the late code above that never runs in a
       played frame is compiled for size there (CTR_COLD_OS), and the bytes that frees stay a hole in place, so
       nothing after it moves. Whole cold loading-screen functions fill the hole (z_loadscreen.c names them
       .text.h1hole.<hole> with CTR_H1_SEC, outside .text.late.* so no catch-all takes them first); a pad ends it
       on the stage address mod 4096 (CMake substitutes H1<HOLE>_TEXT_PHASE; other targets: the pad's own start,
       0 B), unless the hole starts past its fixed end (<HOLE>_TEXT_LIMIT: a test profile's extra late code; then
       0 B). The ASSERTs after this block stop a release link if any hole is overfilled. The other H1 holes have
       the same form. */
    *(.text.h1hole.loadtime)
    __h1loadtime_text_gap_start = ABSOLUTE(.);
    . += __h1loadtime_text_gap_start <= /* H1LOADTIME_TEXT_LIMIT */ __h1loadtime_text_gap_start
         ? ((/* H1LOADTIME_TEXT_PHASE */ 0 - __h1loadtime_text_gap_start) & 4095) : 0;
    __h1loadtime_text_gap_end = ABSOLUTE(.);
    *(EXCLUDE_FILE (*z_hitcheck.o) .text.late.colflip)
    /* colflip: collision_compat.c is all late code; this takes its out-of-line copies of header functions
       (rvalue.h's RValue_toRealOther and RValue_toInt32Other, renamed there), which can't carry the section attribute. */
    *collision_compat.o(.text .text.*)
    *(.text.late.heapfrag)
    /* Not listed yet: */
    *(.text.late.utpolish)
    *(.text.late.titanthrash .text.late.titanthrash.*)
    /* screens (after relprep): after every late input already linked, so that none of those moves. */
    *(.text.late.screens)
    /* screens: libctru's CFGU_GetModelNintendo2DS, first linked by it (the original 2DS's backlight), kept out of .text,
       where a library function new to the link would move every function after it. Then ctr_screens.c's constants:
       the late constants' reserve is too small for them on some targets. */
    *(.text.CFGU_GetModelNintendo2DS)
    *(.rodata.screens_in_text)
    /* colflip: UNDERTALE's collision rules (collision_gm14.c, all late code), after every late input
       already linked, then that file's out-of-line copies of header functions (none expected). */
    *(.text.late.colflip_gm14)
    *collision_gm14.o(.text .text.*)
    /* benchromfs (after colflip_gm14): the pre-window observer, after every late input already linked. */
    *(.text.late.benchromfs.prewindow)
    /* noports (after benchromfs): the native port slots' late code, after every late input already linked. */
    *(.text.late.noports)
    *(.text.late.noports3)
    /* tpaggrow (after noports): dynamic texture-page slots, after every late input already linked. */
    *(.text.late.tpaggrow)
    /* contention (after tpaggrow): the Old models' tile copies in VRAM. */
    *(.text.late.contention)
    /* texcache (after contention): packed-copy value ranking. */
    *(.text.late.texcache)
    /* knfuse (after texcache): Native fusion. */
    *(.text.late.knfuse)
    /* coverage (after knfuse): the RomFS bench supplement and the state dump's name helper. */
    *(.text.late.coverage)
    *(.text.h1hole.coverage)
    __h1coverage_text_gap_start = ABSOLUTE(.);
    . += __h1coverage_text_gap_start <= /* H1COVERAGE_TEXT_LIMIT */ __h1coverage_text_gap_start
         ? ((/* H1COVERAGE_TEXT_PHASE */ 0 - __h1coverage_text_gap_start) & 4095) : 0;
    __h1coverage_text_gap_end = ABSOLUTE(.);
    /* o3titan8 (after coverage): reserved for its opt-in phase layout; empty in default builds. */
    *(.text.late.o3titan8)
    /* lockfix (after o3titan8): empty selectors (main's titanthrash 210e822d carries the fix). */
    *(.text.late.lockfix)
    /* typed3 (after lockfix): typed AOT helpers and binding validation. */
    *(.text.late.typed3)
    /* texcache-f1 (after typed3): Smart smoothing's first-look scans. */
    *(.text.late.texcachef1)
    /* alarm14 (after texcache-f1): UNDERTALE's alarm setter (alarm_gm14.c, all late code), then that
       file's out-of-line copies of rvalue.h's conversions. */
    *(.text.late.alarm14)
    *alarm_gm14.o(.text .text.*)
    /* uthud (pixfix A, after alarm14; utgrid reverted): view_snap, UNDERTALE only. */
    *(.text.late.uthud)
    /* utline (after uthud): utpolish's whole-texel thin lines (the Undyne shield). */
    *(.text.late.utpolish.line)
    /* pixfix (task D, DELTARUNE only): after utline, so that none of those moves. */
    *(.text.late.pixfix)
    /* exithang (after pixfix D): bounded exit, deadline and exit log (ctr_exit.c, ctr_exit_log.c). */
    *(.text.late.exithang)
    /* colline (colflip follow-up check, slim; after exithang): UNDERTALE's line, circle, distance and colour builtins (colline_gm14.c, all late code),
       after every late input already linked, then that file's out-of-line copies of rvalue.h's conversions. */
    *(.text.late.colline_gm14)
    *colline_gm14.o(.text .text.*)
    /* menupause (after colline): the options menu holds the audio (ctr_audio_system.c, ctr_video.c).
       Its backlight and screenshot code in ctr_screens.c goes in that file's .late.screens sections. */
    *(.text.late.menupause)
    /* utaudio (after menupause): ctr_audio_system.c's late code, then its constants (the late constants'
       reserve is too small on UNDERTALE New). */
    *(.text.late.utaudio)
    *(.rodata.utaudio_in_text)
    /* ringstart (after utaudio): contention's command ring start reuse and run-on (ctr_gpu_queue.c). */
    *(.text.late.ringstart)
    /* pixgrid (pixfix task F, UNDERTALE only; after ringstart), so that none of those moves. Then its
       constants (those in ctr_pixgrid.c and the tables at the end of ctr_renderer.c), as screens' are: UNDERTALE
       New's late constants page is nearly full. */
    *(.text.late.pixgrid)
    *(.rodata.pixgrid_in_text)
    /* btnprompt (after pixgrid): UNDERTALE's console prompts, then their constants (z_btnprompt.c and
       z_btnprompt_ctr.c, so the late constants' reserve takes nothing), then those files' out-of-line copies of
       header functions and literals (none expected). */
    *(.text.late.btnprompt)
    *(.rodata.btnprompt_in_text)
    *z_btnprompt*(.text .text.RValue_* .text.DataWin_* .rodata .rodata.str*)
    /* argui (after btnprompt): options menu, first-boot hint and FPS counter (ctr_argui.c), then its
       constants: the late constants' reserve would keep 703 B on UNDERTALE New with them (new late
       constants go in the late text block). */
    *(.text.late.argui)
    *(.rodata.late.argui)
    /* utqa (UT 1.0 QA; after argui): outline rectangles' edges in whole texels at half resolution. */
    *(.text.late.utqa)
    *(.rodata.utqa_in_text)
    /* exithang follow-up (after utqa): bounded diagnostic file delivery, then its 12 B table
       (CtrExit_filesLinkState; new late constants go in the late text block). */
    *(.text.late.exithang.files)
    *(.rodata.late.exithang.files)
    /* chapterleak (after the exithang follow-up): the chapter switch gives back the renderer's effect
       textures (z_chapterleak.c, ctr_renderer.c's tail). */
    *(.text.late.chapterleak)
    /* texevict (after chapterleak): keepLinearFloor's one-tile eviction. */
    *(.text.late.texevict)
    /* pixpress (pixfix task E, DELTARUNE only): at the end of the list, so that none of those moves; its
       constants after it. */
    *(.text.late.pixpress)
    *(.rodata.pixpress_in_text)
    /* pixnslice (pixfix task C, DELTARUNE only): after pixpress, so that none of those moves; its constants after it. */
    *(.text.late.pixnslice)
    *(.rodata.pixnslice_in_text)
    /* utaudio (after pixnslice): the declick and loop-seam code (ctr_audio_system.c, ctr_audio_utaudio.h's
       UTA_LATE), then its constants (new late constants go in the late text block). The earlier
       utaNoticeMissing stays alone in .text.late.utaudio above, so nothing linked after it moves. */
    *(.text.late.utaudio2)
    *(.rodata.late.utaudio)
    /* kawkaw (after utaudio): palette copies lend from tiles no one wanted since the room began. */
    *(.text.late.kawkaw)
    /* thrashport (after kawkaw): Old palette-copy retries (ctr_renderer_palette_retry.inc). */
    *(.text.late.thrashport)
    /* exithang mid-file follow-up (after thrashport): GSP stack and bounded TCP tail drain. */
    *(.text.late.exithang.midfile)
    /* Only the newly referenced public wrappers: soc_recvfrom.o's internal
       SOC helpers already exist in the baseline and keep their slots. */
    *libctru.a:soc_recv.o(.text.recv)
    *libctru.a:soc_recvfrom.o(.text.recvfrom .rodata.recvfrom.str1.4)
    /* layerfix (last): layer Draw mutation helpers (runner.c, vm_builtins.c). */
    *(.text.late.layerfix)
    /* argtower (after layerfix): Old-model Flowery tower faces (ctr_renderer.c, main.c). */
    *(.text.late.perfflowery)
    /* vramtouch (after argtower): Azahar only, every new VRAM block touched (ctr_vram_touch.c). */
    *(.text.late.vramtouch.*)
    /* texprep (after vramtouch): the page header filled with its padding cleared (ctr_texture_pack.c). */
    *(.text.late.texprep)
    /* nativemac (relprep; after texprep): UNDERTALE's macOS data (ctr_data_version.c's later rows and
       their lookup, ctr_pixgrid.c's second key), then its constants (in the late text block, as utaudio's). */
    *(.text.late.nativemac)
    *(.rodata.nativemac_in_text)
    /* argcrash (after nativemac): friendly crash screen and release-quiet logging (z_argcrash.c). */
    *(.text.late.argcrash)
    *(.rodata.argcrash_in_text)
    /* engfix (after argcrash): game_end closes the game (main.c) and the spare-texture GPU wait (ctr_renderer.c, ctr_gpu_queue.c). */
    *(.text.late.engfix)
    /* optmenu (after engfix): the release options menu (ctr_optmenu.c), then its constants. */
    *(.text.late.optmenu)
    *(.rodata.late.optmenu)
    *(.text.late.coverage.rooms)
    /* pillar (after coverage): exact fountain mesh and its constants, DELTARUNE only. */
    *(.text.late.pillar)
    *(.rodata.pillar_in_text)
    /* loadscreen (after pillar): the loading screens' thread, drawing and load wraps (z_loadscreen.c). */
    *(.text.late.loadscreen)
    *(.rodata.loadscreen_in_text)
    /* roomplan (after loadscreen): the room plan (z_roomplan.c), its constants after it. */
    *(.text.late.roomplan)
    *(.rodata.roomplan_in_text)
    /* freebytes H1 (UNDERTALE Old only): the loading screen above gave M B of whole functions to the H1 holes, so
       this pad of M - 4096 B (M mod 4096, on the stage address mod 4096) moves all the late code below by exactly
       -4096 B: one whole I-cache set period, so every function below keeps its cache sets. Other targets: 0 B. */
    __h1rend_text_gap_start = ABSOLUTE(.);
    . += __h1rend_text_gap_start <= /* H1REND_TEXT_LIMIT */ __h1rend_text_gap_start
         ? ((/* H1REND_TEXT_PHASE */ 0 - __h1rend_text_gap_start) & 4095) : 0;
    __h1rend_text_gap_end = ABSOLUTE(.);
    /* engfix item 6 (after roomplan): the Flowery dash floor copy (ctr_renderer.c), DELTARUNE only. */
    *(.text.late.engfix6)
    /* roomload (after engfix item 6): the room change finishes the room's code and tile reads (z_roomload.c,
       ctr_textures.c's tail). */
    *(.text.late.roomload)
    /* roomload: its constants (z_roomload.c), here because the late constants' reserve is short on UNDERTALE New. */
    *(.rodata.roomload_in_text)
    /* cmdlabel (after roomload; DELTARUNE only): the command-label prototype, then its constants. */
    *(.text.late.cmdlabel)
    *(.rodata.cmdlabel_in_text)
    /* o2crash (after cmdlabel): the lab guard's sleep, parked when the heap is gone (ctr_lab.c). */
    *(.text.late.o2crash)
    /* rpfix (after o2crash): the rooms.dtm filter by a room index (z_roomplan.c's end), its constants after it. */
    *(.text.late.rpfix)
    *(.rodata.rpfix_in_text)
    /* pillarchk (after rpfix): the fountain's per-cell second-sample transform (ctr_pillar_exact.inc), DELTARUNE
       only. */
    *(.text.late.pillarchk)
    /* boxedge (after pillarchk): thin bars drawn whole texels across at half resolution (ctr_boxedge.c, then its
       layout table at the end of ctr_renderer.c). */
    *(.text.late.boxedge)
    *(.rodata.boxedge_in_text)
    /* dogcheck (after boxedge; DELTARUNE only): the loading screen's dog on its rope (z_loadscreen.c). */
    *(.text.late.dogcheck)
    /* drold (after dogcheck's lines): escape elision's materializer (vm_aot_escape.c), DELTARUNE only. */
    *(.text.late.drold)
    /* drold: the out-of-line copies GCC makes of header inlines for those cold functions (.text.unlikely.*) and
       their strings, so that nothing in the main text or the string pools moves. */
    *vm_aot_escape.o(.text .text.* .rodata .rodata.*)
    /* natsurf6 (after drold): native-scale game surfaces beyond the application surface's size (ctr_natsurf6.c). */
    *(.text.late.natsurf6)
    /* natsurf6: its constants (ctr_natsurf6.c, ctr_renderer.c's Natsurf6_refs/layout), here because the late constants'
       reserve is short on UNDERTALE Old (138 B left before natsurf6). */
    *(.rodata.natsurf6_in_text)
    /* exportclean (after natsurf6): UNDERTALE's prompt string finder (z_btnprompt.c), its 260 B
       slot kept in btnprompt's region. */
    *(.text.late.exportclean)
    /* asgdraw (after exportclean): runs of fine draws held as one (ctr_renderer.c's tail). */
    *(.text.late.asgdraw)
    /* hammer601 (after asgdraw): the never-called function that pads loadRequestedFrom's slot (ctr_textures.c); the pad
       lands in loadRequestedFrom's own section, and --gc-sections drops this 4-byte function. */
    *(.text.late.hammer601)
    /* flowergpu (after hammer601): DELTARUNE New's exact tower face retention (vine_new_retain.inc). */
    *(.text.late.flowergpu)
    /* bggrid (after flowergpu; DELTARUNE only): the battle grid between output pixels, then its constants. */
    *(.text.late.bggrid)
    *(.rodata.bggrid_in_text)
    /* asgroom (after bggrid; both games): room for a whole fine sprite before it
       starts (ctr_renderer.c's asgRoomSlow). */
    *(.text.late.asgroom)
    /* utstall (after asgroom; UNDERTALE only): UNDERTALE's battle and later plan
       tiles in the hidden room load (z_utstall.c, z_roomplan.c's end), then its constants. */
    *(.text.late.utstall)
    *(.text.h1hole.utstall)
    __h1utstall_text_gap_start = ABSOLUTE(.);
    . += __h1utstall_text_gap_start <= /* H1UTSTALL_TEXT_LIMIT */ __h1utstall_text_gap_start
         ? ((/* H1UTSTALL_TEXT_PHASE */ 0 - __h1utstall_text_gap_start) & 4095) : 0;
    __h1utstall_text_gap_end = ABSOLUTE(.);
    *(.rodata.utstall_in_text)
    /* planrec (after utstall; room plan recorder builds only): RoomPlan_recordCode. */
    *(.text.late.planrec)
    /* aotclean (G1, frozen after the late text before it): DELTARUNE's AOT host table
       (aot_hostsyms.cmake), 128 words whatever its count, so that a new host import moves nothing. */
    *(.rodata.late.aotclean)
    /* cut10 (after the frozen host table): defaults and legacy override normalization.
       Appending here keeps the existing host-table data at its pinned address. */
    *(.text.late.cut10)
    /* panelgrid (cmdlabel, after cut10 and so after the frozen host table; DELTARUNE only,
       ctr_panelgrid.c): the battle panel on the pixel grid, then its constants. */
    *(.text.late.panelgrid)
    *(.rodata.panelgrid_in_text)
    /* benchfid (after panelgrid, so after the frozen host table): the bench
       window hook, the hidden room-change frame reporter, then its constants. */
    *(.text.late.benchfid)
    *(.text.late.benchfid.hidden)
    *(.text.late.benchfid.hidden.constants)
    /* crispart (after benchfid, so after the frozen host table; DELTARUNE
       only): native art pack/runtime (z_crispart.c and ctr_renderer.c's accessors); constants follow
       its code in the text reserve, as cmdlabel. */
    *(.text.late.crispart)
    *(.rodata.late.crispart)
    /* First linked by crispart's private-atlas destruction; keep this library entry out of the frozen .text. */
    *ctr_gpu_queue.o(.text.C3D_FrameSync)
    /* smartcut (after crispart, so after the frozen host table; both games): Smart smoothing's
       boxes only where read (ctr_renderer.c's and ctr_benchmark.c's tails), then its constants (in the late text
       block, as on its branch). */
    *(.text.late.smartcut)
    *(.rodata.smartcut_in_text)
    /* inputlate (after smartcut, so after the frozen host table; UNDERTALE only): the HID
       latch (ctr_input.c, z_inputlate.c), then its constants. */
    *(.text.late.inputlate)
    *(.rodata.inputlate_in_text)
    /* smalltext (after inputlate, so after the frozen host table; UNDERTALE only): Crisp small
       text's opt-in test keys (z_smalltext.c, all late code), then its constants and the table at ctr_renderer.c's
       end, then that file's out-of-line copies of header functions. */
    *(.text.late.smalltext)
    *(.rodata.smalltext_in_text)
    /* freebytes phase pad: UNDERTALE reads settings.ini's path from z_loadscreen.c, so z_smalltext.o's constants
       are shorter; this pad keeps its out-of-line header copies (TextUtils_decodeUtf8) on the reference phase. CMake
       substitutes SMALLTEXTRO_TEXT_PHASE (the reference address mod 32 here; DELTARUNE: the pad's own start, 0 B). */
    __smalltextro_text_gap_start = ABSOLUTE(.);
    . += ((/* SMALLTEXTRO_TEXT_PHASE */ 0 - __smalltextro_text_gap_start) & 31);
    __smalltextro_text_gap_end = ABSOLUTE(.);
    *z_smalltext.o(.text .text.* .rodata .rodata.*)
    /* Phase pad (as utflames', below): SMALLTEXT_TEXT_PHASE, the fixed address mod 32 after smalltext's group, so
       growth there (flowend's atlas) does not re-phase pacer, oomport and the utflames group. */
    __smalltext_text_gap_start = ABSOLUTE(.);
    . += ((/* SMALLTEXT_TEXT_PHASE */ 0 - __smalltext_text_gap_start) & 31);
    __smalltext_text_gap_end = ABSOLUTE(.);
    /* pacer (after smalltext, so after the frozen host table; both games): log-only bench
       timing (ctr_bench_io.c) and the FPS marker (ctr_fps_clock.c), then their constants. */
    *(.text.late.pacer)
    *(.rodata.pacer_in_text)
    *(.text.late.pacer_io)
    *(.rodata.pacer_io_in_text)
    /* Defensive placement for any new readonly input. The policy's direct
       volatile-source copy also avoids mergeable string pools: their suffix
       merging can remove old strings elsewhere in this same late block. */
    *ctr_bench_io.o(.rodata .rodata.*)
    *(.text.late.pacer_vc)
    *(.rodata.pacer_vc_in_text)
    *ctr_fps_clock.o(.rodata .rodata.*)
    /* oomport (after pacer; both games): checked optional renderer/history arrays. */
    *(.text.late.oomport)
    /* utflames (after oomport; UNDERTALE only): the fire bullets' fast paths (z_utflames.c) and
       the generated functions' late copies that use them (gmlaot.py's aotu_<n>), then z_utflames.c's out-of-line
       copies of header functions (none expected). */
    *(EXCLUDE_FILE (*aot_table.o) .text.late.utflames)
    /* Phase pad (as utflames', below): UTFAOT_TEXT_PHASE, the fixed address mod 32 after z_utflames.o's fast paths,
       so their growth does not re-phase the generated aotu_<n> copies after them (same order as before). */
    __utfaot_text_gap_start = ABSOLUTE(.);
    . += ((/* UTFAOT_TEXT_PHASE */ 0 - __utfaot_text_gap_start) & 31);
    __utfaot_text_gap_end = ABSOLUTE(.);
    *(.text.late.utflames)
    *z_utflames.o(.text .text.* .rodata .rodata.*)
    /* Phase pad: the smallest pad (0-31 B) that puts the next late
       function on its reference cache-line phase, so growth of utflames above does not re-phase the
       hot code after it. CMake substitutes UTFLAMES_TEXT_PHASE (the reference address mod 32, per model; DELTARUNE:
       the start itself, a 0 B pad). See docs/3ds-hardware.md, "Late-code phase pads". */
    __utflames_text_gap_start = ABSOLUTE(.);
    . += ((/* UTFLAMES_TEXT_PHASE */ 0 - __utflames_text_gap_start) & 31);
    __utflames_text_gap_end = ABSOLUTE(.);
    /* utflowey (after utflames; both games): the room load's swap of older rooms' tiles
       (ctr_textures.c's end), then its constants. */
    *(.text.late.utflowey)
    *(.rodata.utflowey_in_text)
    /* utflowey: UNDERTALE's two Flowey copies, their constants and out-of-line helpers. The Old Opera copy and
       its read helper link at .text_opera_petal. DELTARUNE's AOT has no aot_late.c. */
    /* freebytes: phase pads inside aot_late.o: its conversion helpers first; then aotSlotFind,
       requireMessageFormatted and the store helper, in a fixed order, on a fixed phase of its aotSlotFind
       (AOTLHELP_TEXT_PHASE); then the generated copies (aotl_<n>) and the constants, aotl_31 on a fixed phase
       (AOTLGEN_TEXT_PHASE), the constants last. The same in the cold-only build, where aot_late.o keeps its own
       copies. DELTARUNE: 0 B. */
    /* Kept when nothing calls it. The generated slow halves are calls into the
       main code (vm_aot.h, AOT_SLOW_HALVES_DEFINE), so aot_late.o's conversion helper has no caller left and
       the link would drop its 36 B, which moves the aotlhelp hole's code. KEEP holds its place; it may be
       dropped together with a change of the hole or the phase. */
    KEEP(*aot_late.o(.text.RValue_* .text.aotToInt32Slow .text.AotLate_toInt32Slow))
    *(.text.h1hole.aotlhelp)
    __aotlhelp_text_gap_start = ABSOLUTE(.);
    . += __aotlhelp_text_gap_start <= /* AOTLHELP_TEXT_LIMIT */ __aotlhelp_text_gap_start
         ? ((/* AOTLHELP_TEXT_PHASE */ 0 - __aotlhelp_text_gap_start) & /* AOTLHELP_TEXT_MASK */ 31) : 0;
    __aotlhelp_text_gap_end = ABSOLUTE(.);
    /* Opera changes GCC's input-section order in aot_late.o. Select aotSlotFind first to keep the order fixed. */
    *aot_late.o(.text.aotSlotFind*)
    *aot_late.o(.text.requireMessageFormatted* .text.aotStoreSlow .text.AotLate_storeSlow)
    *(.text.h1hole.aotlgen)
    __aotlgen_text_gap_start = ABSOLUTE(.);
    . += __aotlgen_text_gap_start <= /* AOTLGEN_TEXT_LIMIT */ __aotlgen_text_gap_start
         ? ((/* AOTLGEN_TEXT_PHASE */ 0 - __aotlgen_text_gap_start) & /* AOTLGEN_TEXT_MASK */ 31) : 0;
    __aotlgen_text_gap_end = ABSOLUTE(.);
    *aot_late.o(.text .text.*)
    *aot_late.o(.rodata .rodata.*)
    /* freebytes phase pad: aot_late.o now holds the one aotStoreSlow and drops its own conversion copies, so the
       utflowey, krsharp and utsfx code after it (Smalltext_drawTexture) keeps the reference phase. CMake substitutes
       AOTLATE_TEXT_PHASE (the reference address mod 32 here; DELTARUNE: 0 B). */
    *(.text.h1hole.aotlate)
    __aotlate_text_gap_start = ABSOLUTE(.);
    . += __aotlate_text_gap_start <= /* AOTLATE_TEXT_LIMIT */ __aotlate_text_gap_start
         ? ((/* AOTLATE_TEXT_PHASE */ 0 - __aotlate_text_gap_start) & /* AOTLATE_TEXT_MASK */ 31) : 0;
    __aotlate_text_gap_end = ABSOLUTE(.);
    /* utflowey iteration 3 (UNDERTALE only): Photoshop Flowey's pipe Draw body (z_utflowey.c) and the generated
       functions' wrappers that call it (gmlaot.py's aotu_<n>), their constants, then z_utflowey.c's out-of-line
       copies of header functions (none expected). */
    *(.text.late.utflowey3)
    *(.rodata.utflowey3_in_text)
    *z_utflowey.o(.text .text.* .rodata .rodata.*)
    /* krsharp (smoothux, after utflowey; UNDERTALE only): the KR label kept sharp
       (ctr_krsharp.c), then its constants. */
    *(.text.late.krsharp)
    *(.rodata.krsharp_in_text)
    /* utsfx (after dlgvid; UNDERTALE only): the sound plan (z_utsfx.c, ctr_audio_system.c's
       tail), its constants after it. */
    *(.text.late.utsfx)
    *(.rodata.utsfx_in_text)
    /* freebytes phase pad: z_utsfx.c uses z_roomplan.c's strings, so shimmer, utkill and utdust code after it keeps
       the reference phase. CMake substitutes UTSFX_TEXT_PHASE (the reference address mod 32 here; DELTARUNE: 0 B). */
    __utsfx_text_gap_start = ABSOLUTE(.);
    . += ((/* UTSFX_TEXT_PHASE */ 0 - __utsfx_text_gap_start) & 31);
    __utsfx_text_gap_end = ABSOLUTE(.);
    /* utflames heat shimmer (after utsfx; UNDERTALE only): the shimmer script's builtin
       (z_utflames_waver.c), then its constants. */
    *(.text.late.utflames.waver)
    *z_utflames_waver.o(.text .text.* .rodata .rodata.*)
    /* utkill (after the utflames shimmer; UNDERTALE only): plain sprite draws (ctr_renderer.c's
       tail, utkDrawSprite). Then utdust: destroyed instances leave the object lists in batches, and gravity keeps
       its cosine and sine (z_utdust.c; no constants, and anything else of the file lands here too). */
    *(.text.late.utkill)
    /* freebytes phase pad (as utflames'): UNDERTALE Old's StateHash_runDraw
       (state_hash.c, the last input above) is smaller, so the smallest pad (0-31 B) keeps the late code after it on
       its reference cache-line phase. CMake substitutes STATEHASH_TEXT_PHASE (the reference address mod 32 here; other
       targets: the pad's own start, a 0 B pad). */
    __statehash_text_gap_start = ABSOLUTE(.);
    . += ((/* STATEHASH_TEXT_PHASE */ 0 - __statehash_text_gap_start) & 31);
    __statehash_text_gap_end = ABSOLUTE(.);
    *(.text.late.utdust)
    *z_utdust*(.text .text.* .rodata .rodata.*)
    /* utflames falling water (UNDERTALE only): the generated
       wrapper and the native body of the foreground strips' Draw (z_utflames_wfall.c), then its constants. */
    *(.text.late.utflames.wfall)
    *z_utflames_wfall.o(.text .text.* .rodata .rodata.*)
    /* utold lava (after utflames' falling water; UNDERTALE only): the lava2 script's fast path,
       then the generated numeric caller and regions with their header copies and constants (aot_utold_*.c;
       DELTARUNE emits no such objects). */
    *(.text.late.utlava)
    /* freebytes phase pad: the lava waver's generated loop (aotul_<n>) first, on the reference phase, then the rest
       of aot_utold_loop.o (its own helper copies went to aot_late.o); then the regions file on its phase. CMake
       substitutes UTLAVA_TEXT_PHASE and UTOLDREG_TEXT_PHASE (the reference addresses mod 32 of aotul_11 and
       aotult_11_00B8; DELTARUNE emits neither file: 0 B). */
    *(.text.h1hole.utlava)
    __utlava_text_gap_start = ABSOLUTE(.);
    . += __utlava_text_gap_start <= /* UTLAVA_TEXT_LIMIT */ __utlava_text_gap_start
         ? ((/* UTLAVA_TEXT_PHASE */ 0 - __utlava_text_gap_start) & /* UTLAVA_TEXT_MASK */ 31) : 0;
    __utlava_text_gap_end = ABSOLUTE(.);
    *aot_utold_loop.o(.text.aotul_*)
    /* freebytes: aot_utold_loop.o's conversion helpers (cold-only build), then its own aotSlotFind copy and what
       follows it on a fixed phase (UTLHELP_TEXT_PHASE; DELTARUNE: 0 B), the constants last. */
    *aot_utold_loop.o(.text.RValue_* .text.aotToInt32Slow)
    *(.text.h1hole.utlhelp)
    __utlhelp_text_gap_start = ABSOLUTE(.);
    . += __utlhelp_text_gap_start <= /* UTLHELP_TEXT_LIMIT */ __utlhelp_text_gap_start
         ? ((/* UTLHELP_TEXT_PHASE */ 0 - __utlhelp_text_gap_start) & /* UTLHELP_TEXT_MASK */ 31) : 0;
    __utlhelp_text_gap_end = ABSOLUTE(.);
    *aot_utold_loop.o(.text .text.*)
    *(.text.h1hole.utloop)
    __h1utloop_text_gap_start = ABSOLUTE(.);
    . += __h1utloop_text_gap_start <= /* H1UTLOOP_TEXT_LIMIT */ __h1utloop_text_gap_start
         ? ((/* H1UTLOOP_TEXT_PHASE */ 0 - __h1utloop_text_gap_start) & 4095) : 0;
    __h1utloop_text_gap_end = ABSOLUTE(.);
    *aot_utold_loop.o(.rodata .rodata.*)
    *(.text.h1hole.utoldreg)
    __utoldreg_text_gap_start = ABSOLUTE(.);
    . += __utoldreg_text_gap_start <= /* UTOLDREG_TEXT_LIMIT */ __utoldreg_text_gap_start
         ? ((/* UTOLDREG_TEXT_PHASE */ 0 - __utoldreg_text_gap_start) & /* UTOLDREG_TEXT_MASK */ 31) : 0;
    __utoldreg_text_gap_end = ABSOLUTE(.);
    *aot_utold_*.o(.text .text.* .rodata .rodata.*)
    /* utkill vapor (after utold's lava; UNDERTALE only): the monster dust's native Draw and
       pixel Create (z_utkill_vapor.c), with its strings and anything else of the file. */
    *(.text.late.utkill.vapor)
    *z_utkill_vapor*(.text .text.* .rodata .rodata.*)
    /* utkill swarm (after utkill vapor): the monster dust as a swarm (z_utkill_swarm.c, runner.c's draw list rebuild
       for it; UNDERTALE only), with its strings and anything else of the file. */
    *(.text.late.utswarm)
    *z_utkill_swarm*(.text .text.* .rodata .rodata.*)
    /* utkill waver (after the swarm; UNDERTALE only): the waving rows script's builtin (z_utkill_waver.c), then its
       constants. */
    *(.text.late.utkill.waver)
    *(.text.late.utkill.waverbatch)
    *z_utkill_waver.o(.text .text.* .rodata .rodata.*)
    /* bootlog (after utkill waver, before the catch-all; both games): the boot's log unseen unless Other
       screen is Stats and log (main.c's tail), then its constants. */
    *(.text.late.bootlog)
    *(.rodata.bootlog_in_text)
    /* freebytes phase pad (as statehash's above): four bootlog functions are compiled for size on every target,
       which changes the group. CMake substitutes BOOTLOG_TEXT_PHASE
       (the reference address mod 32 here, per game and model). */
    __bootlog_text_gap_start = ABSOLUTE(.);
    . += ((/* BOOTLOG_TEXT_PHASE */ 0 - __bootlog_text_gap_start) & 31);
    __bootlog_text_gap_end = ABSOLUTE(.);
    /* utasgore (after bootlog, before the catch-all; UNDERTALE only): fine sprites outside the view and in
       steady held runs (ctr_renderer.c's tail, utaFineSprite, which utkDrawSprite hands Smart's fine sprites to). */
    /* codediet (UNDERTALE): utasgore's originals (utaPlan, utaLinear, utaFineDraw,
       utaFineSprite: 7,828 B at the section's end, unused because other copies take their call) left the link
       (.text.utasgore_unused, which gc-sections drops), and their place is a hole counted from the section's own
       start (__h1utasgore_sec_start: ALIGN(4), the input's own alignment, so it is the section's start and moves
       nothing). CMake substitutes H1UTASGORE_TEXT_SIZE: on UNDERTALE Old the section's full size less 4096 (5,624 B),
       so every later late byte moves by exactly -4096 B (one I-cache set period), a 3,732 B hole;
       on UNDERTALE New its full size (9,720 B), so nothing moves (a 7,828 B hole); elsewhere 0, no pad. Relative, not
       an absolute end: dev builds have 0x600 B more late code ahead of it than release builds, so one fixed end
       cannot give both the same move. A longer section (a test profile) pads nothing; release builds ASSERT it is
       not (H1UTASGORE_TEXT_CAP). The packscreen and battletouch holes below take the same form and put everything
       after them back where it was. */
    __h1utasgore_sec_start = ABSOLUTE(ALIGN(4));
    *(.text.late.utasgore)
    *(.text.h1hole.utasgore)
    __h1utasgore_text_gap_start = ABSOLUTE(.);
    . += (__h1utasgore_text_gap_start > __h1utasgore_sec_start && __h1utasgore_text_gap_start <= __h1utasgore_sec_start + /* H1UTASGORE_TEXT_SIZE */ 0) ? (__h1utasgore_sec_start + /* H1UTASGORE_TEXT_SIZE */ 0 - __h1utasgore_text_gap_start) : 0;
    __h1utasgore_text_gap_end = ABSOLUTE(.);
    /* Catch other late text. Objects with later explicit placements are excluded, including z_argcrash.o
       for DELTARUNE's graphics readiness guard. */
    *(SORT_BY_NAME(EXCLUDE_FILE (*z_bottomframe*.o *ctr_optmenu.o *z_bottompaint.o *z_boxcache.o *ctr_screens.o *ctr_rosalina.o *z_rosabl.o *z_dimlight.o *z_utlife.o *z_hitcheck.o *z_utlife_collision.o *z_utlife_collision_membership.o *z_roomload.o *z_upd1_options.o *z_upd1_audio.o *z_upd1_text.o *z_rngexact* *z_thinart.o *z_dlghold.o *z_redpix.o *z_labcut.o *ctr_fpsbox.o *ctr_legal.o *ctr_legal_romfs.o *z_colexact.o *z_utwindow.o *z_asrtext* *z_adpcm* *ctr_adpcm_probe.o *ctr_audio_system.o *z_knightnew_history.o *z_flowcode.o *ctr_data_version.o *z_gogut* *ctr_pixgrid* *z_builderx_review* *z_builderx_new* *z_builderx_old* *z_builderx_receipt* *runner.o *z_loadscreen.o *z_argcrash.o *z_symverdict* *z_smalltext_dr* *z_utstall* *z_sdmigrate* *ctr_renderer.o *z_itemverdict.o *z_phaseplan* *z_utold_scalar* *ctr_benchmark.o *z_sdlat* *vm_builtins.o *z_gamedir* *ctr_flowervramg_promotion.o *ctr_memory.o *ctr_flowervramg_palette.o *ctr_textures.o *z_hashmenu.o *state_hash.o *random.o *z_saveaudit_format.o *z_saveaudit_scan.o *libswkbd_late.a:* *ctr_input.o *ctr_frame_pacer.o *z_shopsplit.o *z_vramtop.o) .text.late.*))
    /* builderx UT-only adapters, after every round-14 fixed section. DR excludes this object. */
    *z_builderx_review*(.text .text.* .rodata .rodata.*)
    *(.text.h1hole.bxreview)
    __h1bxreview_text_gap_start = ABSOLUTE(.);
    . += __h1bxreview_text_gap_start <= /* H1BXREVIEW_TEXT_LIMIT */ __h1bxreview_text_gap_start
         ? ((/* H1BXREVIEW_TEXT_PHASE */ 0 - __h1bxreview_text_gap_start) & 4095) : 0;
    __h1bxreview_text_gap_end = ABSOLUTE(.);
    *(.text.late.builderxnew)
    *(.text.late.builderxold)
    /* drstep (after the builderx adapters; DELTARUNE only, empty in UNDERTALE builds): the
       destroy-reference sweep's loop (runner.c's end). runner.o is out of the catch-all above: its other late
       sections (colflip, layerfix, utkill, utswarm) each have their own line. */
    *(.text.late.drstep)
    /* packscreen (after drstep; both games): the first time setup's texture
       preparation inside the loading screen (z_loadscreen.c's end), then its constants. z_loadscreen.o is out of
       the catch-all above (its other late sections have their own lines). */
    __h1packscreen_sec_start = ABSOLUTE(ALIGN(8));
    *(.text.late.packscreen)
    /* codediet B: UNDERTALE's lsPackRun (1,844 B, the section's end; firstboot's CtrFirstboot_packRun took its call) went:
       an H1 hole that pads the section back to its E' size, H1PACKSCREEN_TEXT_SIZE (3,860 B, UNDERTALE; 0 elsewhere),
       counted from its own start (ALIGN(8), the input's alignment), as utasgore's above. */
    *(.text.h1hole.packscreen)
    __h1packscreen_text_gap_start = ABSOLUTE(.);
    . += (__h1packscreen_text_gap_start > __h1packscreen_sec_start && __h1packscreen_text_gap_start <= __h1packscreen_sec_start + /* H1PACKSCREEN_TEXT_SIZE */ 0) ? (__h1packscreen_sec_start + /* H1PACKSCREEN_TEXT_SIZE */ 0 - __h1packscreen_text_gap_start) : 0;
    __h1packscreen_text_gap_end = ABSOLUTE(.);
    *(.rodata.packscreen_in_text)
    /* symverdict (UNDERTALE only, DELTARUNE New's has its own lines last;
       after packscreen): symmetric halving's first look from the build (z_symverdict.c, all late
       code), then its constants and the table at ctr_renderer.c's end, then that file's out-of-line copies of
       header functions. z_symverdict.o is out of the catch-all above. */
    *(.text.late.symverdict)
    *(.rodata.symverdict_in_text)
    *z_symverdict.o(.text .text.* .rodata .rodata.*)
    /* utstall (after symverdict; UNDERTALE only): the plan scene's
       remaining code read after the tiles (z_utstall.c, its new roomLoadFinish wrap), then its constants.
       z_utstall.o is out of the catch-all above (its other late sections have their own lines). */
    *(.text.late.utstall7)
    *(.rodata.utstall7_in_text)
    /* sdmigrate (after utstall; both games): z_sdmigrate.c, the old SD folder move's stub and DELTARUNE's
       chapter check line, then its constants. z_sdmigrate.o is out of the catch-all above. */
    *(.text.late.sdmigrate)
    *(.rodata.sdmigrate_in_text)
    *z_sdmigrate.o(.text .text.* .rodata .rodata.*)
    /* swkbd (UNDERTALE only): Mettaton's essay opens the software keyboard. It sits after sdmigrate, so that
       nothing linked before it moves; its sections are named outside .text.late.* so that the
       catch-all above leaves them here. z_swkbd.c (a library linked after libctru's original members) with its
       constants and anything else of that library, then the library code it brings in: libctru's keyboard applet and
       the applet launch functions apt.o had not linked. */
    /* Pin the original compiler order; the applet bodies now have retained branch entries. */
    *(.text.swkbd_late.readInt)
    *(.text.swkbd_late.refuseXZ)
    *(.text.swkbd_late.keyFor)
    *(.text.swkbd_late.takeText)
    *(.text.swkbd_late.lookupVarId)
    *(.text.swkbd_late.resolve)
    *(.text.swkbd_late.finishFeed)
    *(.text.swkbd_late.openKeyboard)
    *(.text.swkbd_late.readPrompt)
    *(.text.swkbd_late.findEssay)
    *(.text.swkbd_late.watchStep)
    *(.text.swkbd_late.feedStep)
    *(.text.swkbd_late.CTR_STEP_SWKBD)
    *(.text.swkbd_late.CTR_ENDFRAME_SWKBD)
    *(.rodata.swkbd_late)
    /* The library's named sections are explicit; leave essayend's new section for the append below. */
    *libswkbd_late.a:*(.text .rodata)
    *libctru.a:swkbd.o(.text .text.* .rodata .rodata.*)
    *libctru.a:apt.o(.text.aptLaunchLibraryApplet .text.APT_PrepareToStartLibraryApplet .text.APT_StartLibraryApplet
                     .text.aptSetMessageCallback .text.APT_SendParameter)
    /* symverdict on DELTARUNE New (last; empty in other builds): the same
       code as UNDERTALE's above, compiled through z_symverdict_dr.c with sections named symverdict_dr, then its
       constants and ctr_renderer.c's Symverdict_layout. z_symverdict_dr.o is out of the catch-all above. */
    *(.text.late.symverdict_dr)
    *(.rodata.symverdict_dr_in_text)
    *z_symverdict_dr.o(.text .text.* .rodata .rodata.*)
    /* smartcut (after symverdict on DELTARUNE New; UNDERTALE only): Smart smoothing's tile
       quads straight into the batch (ctr_renderer.c's tail), then its test-build constants. */
    *(.text.late.smartdirect)
    *(.rodata.smartdirect_in_text)
    /* smartcut item verdicts (after smartcut D; both games): the build's per-item Smart smoothing verdicts, read at a
       room change through the CtrRenderer_loadFontVerdicts chain (z_itemverdict.c, ctr_wrap_chain.h), then its
       constants. Then any other late text of ctr_renderer.c and z_itemverdict.c, both out of the catch-all above
       (every other late section of ctr_renderer.c has its own line before it). */
    *(.text.late.itemverdict)
    *(.rodata.itemverdict_in_text)
    /* dimlight: keep the renderer's existing sorted inputs here; its new helper
       belongs to the appended line, after every fixed hole. */
    *ctr_renderer.o(.text.late.asgdraw)
    *ctr_renderer.o(.text.late.asgroom)
    *ctr_renderer.o(.text.late.chapterleak)
    *ctr_renderer.o(.text.late.cmdlabel)
    *ctr_renderer.o(.text.late.contention)
    *ctr_renderer.o(.text.late.crispart)
    *ctr_renderer.o(.text.late.engfix)
    *ctr_renderer.o(.text.late.engfix6)
    *ctr_renderer.o(.text.late.knfuse)
    *ctr_renderer.o(.text.late.krsharp)
    *ctr_renderer.o(.text.late.natsurf6)
    *ctr_renderer.o(.text.late.oomport)
    *ctr_renderer.o(.text.late.roomload)
    *ctr_renderer.o(.text.late.screens)
    *ctr_renderer.o(.text.late.smartbatch)
    *ctr_renderer.o(.text.late.smartcut)
    *ctr_renderer.o(.text.late.smartdirect)
    *ctr_renderer.o(.text.late.texcache)
    *ctr_renderer.o(.text.late.texcachef1)
    *ctr_renderer.o(.text.late.utasgore)
    *ctr_renderer.o(.text.late.utasgore.probe)
    *ctr_renderer.o(.text.late.utflpk)
    *ctr_renderer.o(.text.late.utkill)
    *ctr_renderer.o(.text.late.utpolish.line)
    *ctr_renderer.o(.text.late.utqa)
    *z_itemverdict.o(SORT_BY_NAME(.text.late.*))
    /* rosalina2 (after smartcut's item verdicts; both games): the Rosalina watcher
       (ctr_rosalina.c and the accessor at ctr_screens.c's end), then its constants. Named outside .text.late.* so the
       catch-all above leaves them here. */
    *(.text.rosalina2_late)
    *(.rodata.rosalina2_in_text)
    /* dimlight helpers stay for the appended line. Existing watcher text
       is selected above; do not swallow new .text.late.* inputs here. */
    *ctr_rosalina.o(.text .text.rosalina2_late .rodata .rodata.*)
    /* tilerun (after rosalina2; both games): drawRoom's and utkDrawRoom's runs of legacy
       tiles, one call per run (runner.c's end). */
    *(.text.late.tilerun)
    /* utflames native answers (after tilerun; UNDERTALE only): collision_circle's no-hit answer
       (z_utflames.c's end), then its constants. */
    *(.text_utfnative_late)
    *(.rodata_utfnative_late)
    /* utflames helix (after the native answers; UNDERTALE only): the sine shape's step (z_utflames.c's end). */
    *(.text_utfhelix_late)
    /* Phase pad (as utflames' above): UTFHELIX_TEXT_PHASE, the fixed address mod 32 after the helix step. */
    __utfhelix_text_gap_start = ABSOLUTE(.);
    . += ((/* UTFHELIX_TEXT_PHASE */ 0 - __utfhelix_text_gap_start) & 31);
    __utfhelix_text_gap_end = ABSOLUTE(.);
    /* utflowey (after utflames helix; UNDERTALE only): a cut scene's copy-backed tiles look
       older in play (z_utstall.c __wrap_RoomLoad_collect), then its constant. */
    *(.text.late.utflpin)
    *(.rodata.utflpin_in_text)
    /* phaseplan (DELTARUNE only, after utflpin): a long room's later tiles readied a phase ahead
       (z_phaseplan.c), then its constants. z_phaseplan.o is out of the catch-all above. */
    *(.text.late.phaseplan)
    *(.rodata.phaseplan_in_text)
    *z_phaseplan.o(.text .text.* .rodata .rodata.*)
    /* utold scalar3 (after phaseplan; UNDERTALE only): the lava's numeric draw_sprite_part call
       (z_utold_scalar.c, all late code; z_utold_scalar.o is out of the catch-all above), then the registered builtin's
       address it compares against (vm_builtins.c's end). */
    *(.text.late.utoldscalar)
    *z_utold_scalar.o(.text .text.* .rodata .rodata.*)
    *(.rodata.utoldscalar_in_text)
    /* pacer RAM spool (after utold scalar3; both games): the bench's result files kept in RAM
       until an excluded boundary, the run's end or a normal quit (ctr_benchmark_rows.inc), then its constants. Then any
       other late text of ctr_benchmark.c, which is out of the catch-all above (its other late sections have their own
       lines before it). */
    *(.text.late.pacer_rows)
    *(.rodata.pacer_rows_in_text)
    *ctr_benchmark.o(SORT_BY_NAME(.text.late.*))
    /* builderx receipt binding: archive timestamp lookup is cold too. */
    *(.text.late.builderxreceipt)
    *libctru.a:archive_dev.o(.text.archive_getmtime)
    *libctru.a:fs.o(.text.FSUSER_ControlArchive)
    /* gogut: GOG-only compatibility and lab root moved to the end of late text:
       see the gogut lines after bakkeep. */
    /* sdlat (after symverdict_dr): profile-only Azahar SD elapsed floors. */
    *(.text.late.sdlat) *z_sdlat*(.text .text.*)
    /* benchshown (after sdlat; both games): the bench's presentation v1 fields
       (ctr_benchfid_rooms.inc's end), then their constants. Named outside .text.late.* so that the catch-all above
       leaves them here. */
    *(.text.benchshown_late .text.benchshown_late.*)
    /* utstall (after benchshown; both games): the reader's game-thread reads on the game thread's open files
       (ctr_tile_reader.c and ctr_textures.c tails). Named apart from .text.late.* so the catch-all leaves it here. */
    *(.text.utstall8_late)
    /* utstall item 8 step 1b' (both games): a finished pack worker closes its data.win (ctr_texture_pack.c's tail). */
    *(.text.utstall8b_late)
    /* utstall item 8 step 1c (both games): the complete marker stands in for the worker's header checks. */
    *(.text.utstall8c_late)
    /* utflowey packed tier (after utstall; UNDERTALE only): a page is promoted only
       on a repeat SD read, and the Old budget comes from the game's measured heap need (z_utstall.c utflPkCollect),
       then its constant. */
    *(.text.late.utflpk)
    *(.rodata.utflpk_in_text)
    /* drresid (DELTARUNE New; empty in other builds): fights' later tiles streamed in ahead of
       their first draw (z_drresid.c). Its sections aren't named .text.late.*, so no catch-all above takes them. */
    *(.text.drresid_late)
    *(.rodata.drresid_late)
    *z_drresid.o(.text .text.* .rodata .rodata.*)
    /* utold partial sprites (both games): draw_sprite_part's partial-tile path
       (ctr_renderer_parts.inc). Named outside .text.late.* so ctr_renderer.o's own late line above leaves it here. */
    *(.text.utpart_late)
    /* cheaplevers target FPS (after utold partial sprites; both games): the game-visible
       simulation rate (vm_builtins.c, out of the catch-all above; its noports3 code has its own line). */
    *(.text.late.cheaplevers)
    /* freebytes phase pad: UNDERTALE 3DS aliases gameFpsRealTarget to gameFpsTarget, so the code after it
       (utfldraw, Asgore's UtFlames_borderDraw) keeps the reference phase. CMake substitutes CHEAPLEVERS_TEXT_PHASE
       (the reference address mod 32 here; DELTARUNE: 0 B). */
    __cheaplevers_text_gap_start = ABSOLUTE(.);
    . += ((/* CHEAPLEVERS_TEXT_PHASE */ 0 - __cheaplevers_text_gap_start) & 31);
    __cheaplevers_text_gap_end = ABSOLUTE(.);
    /* builderx chapter setup (after cheaplevers; DELTARUNE only in effect): the uncached
       chapter check's setup line (z_loadscreen.c, out of the catch-all above). */
    *(.text.late.builderxhash)
    /* utflowey turned culls (after builderx, before flowhalf; UNDERTALE only): a turned
       run's petals outside the view tested against the kept pre-cull state (ctr_renderer.c's end). Named outside
       .text.late.* so ctr_renderer.c's catch-all above leaves it here. */
    *(.text.utfldraw_late)
    /* flowhalf (before utflowey R4; UNDERTALE o3ds halfart builds and halfcensus test builds only, so no other build has it): the
       half-resolution art patch's wraps (ctr_halfart.c) and the draw-scale census (ctr_halfcensus.c). Named outside
       .text.late.* so the catch-all above leaves it here and nothing before it moves. */
    *(.text_flowhalf_late)
    /* spikerec (after flowhalf; playtest builds with build.sh's spikerec word only, both
       games, so no release build has these sections): the spike recorder
       (z_spikerec.c, ctr_audio_system.c's accessor), its constants, then that file's out-of-line copies (none
       expected). Named outside .text.late.* so the catch-all above leaves it here. */
    *(.text.spikerec_late)
    *(.rodata.spikerec_in_text)
    *z_spikerec.o(.text .text.* .rodata .rodata.*)
    /* hintpos (after spikerec; both games): the first-boot hint ("SELECT: Options") drawn
       off the game's picture (ctr_hintpos.c), then its constants, then that file's out-of-line copies (none
       expected). Named outside .text.late.* so the catch-alls above leave them here. */
    *(.text.hintpos_late)
    *(.rodata.hintpos_in_text)
    *ctr_hintpos.o(.text .text.* .rodata .rodata.*)
    /* builderx exact cold verification (after hintpos; DELTARUNE in effect): the
       cold chapter SHA checker (ctr_data_version_cold.inc) and its constants. */
    *(.text.late.builderxcold)
    *(.rodata.builderxcold_in_text)
    /* soulshake (after builderx; UNDERTALE only): view_snap stands down while the view
       scrolls (ctr_uthud_snap.c's end). Named outside .text.late.* so the catch-all leaves it here. Then the Crisp
       soul's place allowance (z_smalltext.c's end), named outside .text.* so z_smalltext.o's line leaves it here too.
       Last so that nothing merged before it moves. */
    *(.text.soulshake_late)
    *(.text_soulshake_crisp)
    /* gamedir (after soulshake; both games): the game folder's listing
       and settings.ini's copy (z_gamedir.c), then its constants on DELTARUNE Old 3DS only (late constants elsewhere,
       .rodata_gamedir2_late). z_gamedir.o is out of the catch-all above. */
    *(.text.late.gamedir)
    *(.rodata.gamedir_in_text)
    *z_gamedir.o(.text .text.* .rodata .rodata.*)
    /* gamedir2's menu sounds (ctr_audio_system.c's CtrAudio_menuSound), named outside .text.late.*. */
    *(.text_gamedir2_late)
    /* legalui (after soulshake; both games): the Legal notices and Credits pages
       (ctr_legal.c's end), then their constants (in late text: DELTARUNE Old's late constants had 505 B left).
       Named outside .text.late.* and .rodata.late.* so the catch-alls above leave them here. */
    *(.text.legalui_late)
    *(.rodata.legalui_in_text)
    /* smalltext on DELTARUNE New (after soulshake; empty in other builds): the
       same code as UNDERTALE's smalltext above, compiled through z_smalltext_dr.c with sections named smalltext_dr,
       then its constants and ctr_renderer.c's tables for it. z_smalltext_dr.o is out of the catch-all above. */
    *(.text.late.smalltext_dr)
    *(.rodata.smalltext_dr_in_text)
    *z_smalltext_dr.o(.text .text.* .rodata .rodata.*)
    /* bubbleclip (after soulshake; UNDERTALE only): a writer's carried Crisp line gives pixels back at its
       gaps to keep off its bubble's edge (z_smalltext.c's end), then its constants. Named outside .text.* and
       .rodata.* so z_smalltext.o's line above leaves them here. */
    *(.text_bubbleclip_late)
    /* asgorelong T1 pad (UNDERTALE only): 188 B in bubbleclip's slot, so T1's 188 B shorter stBubbleClip leaves every
       later late symbol where it was (z_smalltext.c, bcPad, ASL_BCPAD words; never read). */
    KEEP(*(.text_asgorelong_bcpad))
    *(.rodata_bubbleclip_late)
    /* credfix (after flowhalf; both games): sound asset gain multiplies each instance's gain
       (ctr_audio_system.c's end) and the start-up notice for a missing credits.txt / Chapter 1 lang_en.json
       (z_credfix.c). Named outside .text.late.* so the catch-all above leaves it here. */
    *(.text.credfix_late)
    /* credfix: UNDERTALE's text lookup front that returns text without an escape before its
       letter loop (gmlaot.py's GETTEXT_FAST), the whole generated file with its constants. */
    *aot_gettext.o(.text .text.* .rodata .rodata.*)
    *(.text.late.flowervramg_cia80)
    *(.text.late.flowervramg_palette)
    *(.text.late.flowervramg_promotion)
    /* flowfull code paging (DELTARUNE New flowcode=lazy builds only, default Off, so no
       release build has these sections): z_flowcode.c. z_flowcode.o is out of the catch-all above. */
    *(.text.late.flowfullcode)
    /* knightnew (DELTARUNE New only, empty elsewhere): z_knightnew_history.c and
       ctr_renderer.c's KnightHistory_layout table. z_knightnew_history.o is out of the catch-all above. */
    *(.text.late.knightnew)
    *(.rodata.knightnew_in_text)
    /* utflowey (after knightnew; UNDERTALE only): a whole set's room load gets the
       time its big pages need on the Old models (z_utstall.c's __wrap_CtrTextures_roomLoadFinish; the earlier wrap
       keeps its bytes as usFinish7), then its constant. z_utstall.o is out of the catch-all above. */
    *(.text.late.utflr4)
    *(.rodata.utflr4_in_text)
    /* utflowey2 (after utflowey; UNDERTALE Old only): packed copies in spare
       linear memory (z_utstall.c's end), then its constants. Named outside .text.late.* so the catch-all above leaves
       it here. */
    *(.text.utfl2_late)
    *(.rodata.utfl2_in_text)
    /* Room binding checks and generated descriptors. Retain the entry points
       used by other objects and the next input's original address. */
    __roomdraw_active = ABSOLUTE(DEFINED(CtrRenderer_chainDodgefront));
    . = __roomdraw_active ? ALIGN(8) : .;
    __roomdraw_check_start = .;
    *(.text.roomdraw_check)
    *(.text.roommap_defs)
    . = __roomdraw_active ? __roomdraw_check_start + 0x64c : .;
    *(.text.roomdraw_end)
    . = __roomdraw_active ? __roomdraw_check_start + 0x720 : .;
    *(.text.dodgefront_late)
    *(.rodata.roomdraw_meta)
    . = __roomdraw_active ? __roomdraw_check_start + 0x854 : .;
    /* credcap (both games): the sound gain
       cap at 1 (ctr_audio_system.c's credcapSetSoundGain). */
    *(.text.credcap_late)
    /* climbnoise (DELTARUNE New only, empty elsewhere): the tower textures' Azahar-only
       linear-memory free (vine_new_retain.inc's cnTowerFree). Named outside .text.late.* so that ctr_renderer.o's
       catch-all above leaves it here. Ahead of leavekeep, so its place holds (exittrail, between them, is empty in
       release builds). */
    *(.text.climbnoise_late)
    /* leavekeep (both games): the lab leaves'
       exit without the heap unmap and the delayed lab crash test (z_leavekeep.c), then their constants. */
    *(.text.leavekeep_late)
    *(.rodata.leavekeep_in_text)
    *z_leavekeep.o(.text .text.* .rodata .rodata.*)
    /* exittrail (build.sh's exittrail word only, never a release): the exit trail
       (z_exittrail.c) and its constants. */
    *(.text.exittrail_late)
    *z_exittrail.o(.text .text.* .rodata .rodata.*)
    /* flowend (after soulshake; both games): queued sound reads between the pieces of a cache decode
       (ctr_audio_system.c's end, the CtrDecoder_read wrap). Named outside .text.late.* so the catch-all leaves it here. */
    *(.text.flowend_late)
    /* flowend: the stream open-ahead's constants (in late text, named outside .rodata.late.*). */
    *(.rodata.flowend_in_text)
    /* cullcrisp (after flowend so its place holds; UNDERTALE, and
       DELTARUNE New through z_smalltext_dr.c): Crisp text wholly out of view draws nothing (z_smalltext.c's end).
       Named outside .text.* so the smalltext lines above leave it here. */
    *(.text_cullcrisp_late)
    *(.text_cullcrisp_dr_late)
    /* repack (DELTARUNE New only): per-room texture repack (ctr_repack.inc). */
    *(.text.repack_late)
    *(.rodata.repack_in_text)
    /* offkill (UNDERTALE only, empty in DELTARUNE): the early destroy of bullets past
       the view (z_offkill.c), then its constants (in late text: UNDERTALE Old's late constants are short), then that
       file's out-of-line copies of header functions (none expected). Named outside .text.late.* so the catch-all above
       leaves it here. */
    __offkill_text_start = ALIGN(4);
    *(.text.offkill_late)
    /* offkillfast: OffKill_roomChange walks the listed objects' lists, 516 B where it was 520; its
       old 520 B stay its own, so its constants and everything after keep their addresses. DELTARUNE: empty, nothing. */
    . = . > __offkill_text_start ? MAX(., __offkill_text_start + 520) : .;
    *(.rodata.offkill_in_text)
    *z_offkill.o(.text .text.* .rodata .rodata.*)
    /* freewins (both games): the draw-pass bounds and fireDrawSubtype's per-instance
       end (runner.c's end). runner.o is out of the catch-all above. */
    *(.text.late.freewins)
    /* freewins (after its runner.c line; both games): the stats block's heap figures (main.c's end). Named outside
       .text.late.* so the catch-all above leaves it here. */
    *(.text.freewins_late)
    /* freewins (after its lines above; both games): ds_map_add's borrowed strings (vm_builtins.c's end)
       and the saved room states on first use (runner.c's end); runner.o and vm_builtins.o are out of the catch-all
       above. Then z_btnprompt.c's slot test for the borrowed strings (UNDERTALE only), named outside .text.late.* so
       the catch-all above leaves it here. */
    *(.text.late.freewins3)
    *(.text.freewins_r3_late)
    /* stallfix (UNDERTALE, and DELTARUNE New only: empty in DELTARUNE Old): the bench's held-frame lines
       CtrAudioSystem_heldLoadTicks), then their constants. Named outside .text.late.* so the catch-alls leave it here. */
    *(.text.stallfix_late)
    *(.text.stallfix_late.constants)
    /* utorder (UNDERTALE only, empty elsewhere): the draw order
       key's wraps (z_utorder.c), then the full rebuild by key (runner.c's end; runner.o is out of the catch-all). */
    *(.text.utorder_late)
    *(.text.late.utorder)
    /* utgapfix (UNDERTALE only): string_char_at's ASCII walk and its binding (z_utflames.c's
       end), then its constant. Named outside .text.* and .rodata.* so z_utflames.o's line above leaves them here. */
    *(.text_utgapfix_late)
    *(.rodata_utgapfix_in_text)
    /* freewins (after its lines above; UNDERTALE only): the whole set's make-room in linear memory
       (z_utstall_l2.c, usWholeEvict), named outside .text.late.* so the catch-all above leaves it here. */
    *(.text.freewins_r4_late)
    /* Generated Draw loop, scalar helpers, existing room hook, literals. */
    . = __roomdraw_active ? ALIGN(8) : .;
    __roomdraw_body_start = .;
    *(.text.roomdraw_body)
    *(.text.roomdraw_math)
    . = __roomdraw_active ? __roomdraw_body_start + 0xae0 : .;
    *(.text.roomdraw_hook)
    *(.rodata.roomdraw_literal)
    . = __roomdraw_active ? __roomdraw_body_start + 0xc6c : .;
    /* writerfront (freebies, after textfront; UNDERTALE Old only, empty elsewhere and in nowriterfront builds): the
       dialogue writer's Draw front, its binding and vm.c's VM_aotSwapFront, then its constants and that file's
       out-of-line copies of header functions. Named outside .text.late.* so the catch-all above leaves it here. */
    *(.text.writerfront_late)
    *(.rodata.writerfront_in_text)
    *z_writerfront.o(.text .text.* .rodata .rodata.*)
    /* noshots (both games): the BenchScript_takeShot wrap that
       skips scene shot steps in timing rows (z_noshots.c). Named outside .text.late.* so the catch-all leaves it here. */
    *(.text.noshots_late)
    *(.rodata.noshots_in_text)
    *z_noshots.o(.text .text.* .rodata .rodata.*)
    /* benchfix (both games): a tour room's warm-up starts after a warp frame longer than the
       warm-up (ctr_benchmark.c's end, the benchfidBeginFrame wrap). Named outside .text.late.* so ctr_benchmark.o's
       line above leaves it here. */
    *(.text.benchfix_late)
    /* benchfix (after it; both games): the sweep start's chapter-1 data.win answer (ctr_benchmark.c's
       end, the _stat_r wrap). */
    *(.text.benchfix_stat_late)
    /* benchfix (after it; both games): a bench window's own budget of utpolish's "Frame over" lines
       (ctr_benchmark.c's end). */
    *(.text.benchfix_lines_late)
    /* freebies restart preload (UNDERTALE only, empty in DELTARUNE): restarting the room into another
       planned scene gets the room load (z_freebies.c), then its constants. Named outside .text.late.* so the
       catch-alls above leave them here. */
    *(.text.freebies_late)
    *(.rodata.freebies_in_text)
    *z_freebies.o(.text .text.* .rodata .rodata.*)
    /* benchfix (both games): the bench's frame work, stat answer and fence timing moved out
       of the wraps above (which keep their slots), the held lines' window boundary and report (ctr_benchmark.c's
       end). Named outside .text.late.* so ctr_benchmark.o's line above leaves it here. */
    *(.text.benchfix_r6_late)
    /* sfxcopy (both games): buildSfx's word-at-a-time dual-mono check and copy
       (ctr_sfxcopy.inc, in ctr_audio_system.c). Named outside .text.late.* so the catch-all leaves it here. */
    *(.text.sfxcopy_late)
    /* freewins (after its other line; UNDERTALE Old only): the overflow allocator's linear piece
       (z_utstall_l2.c), and the heap reliever's wrap that gives it the texture cache; then its log line constants. */
    *(.text.freewins_r4b_late)
    *(.rodata.freewins_r4_in_text)
    /* bboxround (both games): Collision_computeBBox's edge rounding (z_bboxround.c:
       a VFP truncation front, the double's bits for the rest). Named outside .text.late.* so the catch-all above
       leaves it here. */
    *(.text.bboxround_late)

    /* flowpitch (both games): every voice and ctr_video.c's wall clock at the game's
       frame clock (ctr_audio_system.c's end, ctr_music_clock.h) and its log line. */
    *(.text.flowpitch_late)
    *(.rodata.flowpitch_in_text)
    *(.text.late.adpcm .text.late.adpcm.*)
    /* ADPCM's newly linked libctru entry; absent from the frozen UT controls. */
    *(.text.ndspChnSetAdpcmCoefs)
    /* codeclose (UNDERTALE Old only, empty elsewhere): the plan's code after the tiles through
       roomload's coalesced, non-aborting reader (z_roomload.c's end, the RoomPlan_roomCode wrap), then its constants.
       Named outside .text.late.* so the catch-all above leaves it here. */
    *(.text.codeclose_late)
    *(.rodata.codeclose_in_text)
    /* A cached sound's PCM freed once no stopped uta channel reads it (ctr_audio_system.c's end; both games), then
       its literal table and log text. Named outside .text.late.* so the catch-alls above leave them here. */
    *(.text.pcmwait_late)
    *(.rodata.pcmwait_in_text)
    /* boardgrid (DELTARUNE New only, empty elsewhere): Chapter 3's board grid rebuild
       (z_boardgrid.c, bound by gmlaot.py's BOARD_NATIVE). Named outside .text.late.* so the catch-all above leaves it
       here. */
    *(.text.boardgrid_late)
    /* benchfix (both games): the held lines' window boundary, corrected
       (ctr_benchmark.c's end; benchfix's two functions above keep their slots and call these); DELTARUNE Old,
       which has no held lines, has only the tour warm-up's restart (bfTourBefore). Named outside .text.late.* so
       ctr_benchmark.o's line above leaves it here. */
    *(.text.benchfix_r7_late)
    /* frametrace (only in test builds with build.sh's frametrace word, both games, so
       no release build has these sections): the frame trace (z_frametrace.c, the accessors at ctr_benchmark.c's and
       ctr_frame_pacer.c's ends), its constants, then that file's out-of-line copies (none expected). Named outside
       .text.late.* so the catch-all above leaves it here. */
    *(.text.frametrace_late)
    *(.rodata.frametrace_in_text)
    *z_frametrace.o(.text .text.* .rodata .rodata.*)
    /* utold Continue transition (UNDERTALE only, empty in DELTARUNE): the title
       menu's Continue hook (z_utold_contblack.c). Named outside .text.late.* so the catch-alls leave it here. */
    *(.text.utoldcontblack_late)
    *(.rodata.utoldcontblack_late)
    /* lbind (both games): aotBind's name test, offset and blob length first
       (z_lbind.c). Named outside .text.late.* so the catch-all leaves it here. */
    *(.text.lbind_late)
    *z_lbind.o(.text .text.* .rodata .rodata.*)
    /* nopromo (UNDERTALE only, empty in DELTARUNE): once the packed budget is 0
       with nothing packed, Draw asks no promotions (z_freebies.c, the CtrRenderer_endFrame chain's link after
       freebies), then its constants. Named outside .text and .rodata so z_freebies.o's line above leaves them here. */
    *(.late_nopromo)
    *(.late_nopromo_ro)
    /* knightgpu (DELTARUNE New only, empty elsewhere): the application surface's
       unused full-resolution memory lent to hot spilled surfaces (ctr_renderer.c's end). Named
       outside .text.late.* so ctr_renderer.o's own late line above leaves it here. */
    *(.text.knightgpu_late)
    /* utolddtm: rooms.dtm at the reader's stop (ctr_textures.c's tail), then its log
       line. Named outside .text.late.* so the catch-alls above leave it here.
       Padded on UNDERTALE Old so nothing after it moves; empty elsewhere, no pad. The pad is a
       declared gap (__utolddtm_text_gap_*, zero fill, at most the 320 B slot) so check_smoothux_layout names it. */
    __utolddtm_late_start = .;
    *(.text.utolddtm_late)
    *(.rodata.utolddtm_late)
    __utolddtm_text_gap_start = ABSOLUTE(.);
    . = . > __utolddtm_late_start ? __utolddtm_late_start + 320 : .;
    __utolddtm_text_gap_end = ABSOLUTE(.);
    /* utext (UNDERTALE only, empty elsewhere): steady text
       glyphs straight into the open batch (ctr_renderer.c's end, utxEmitPageRegion). Named outside .text.late.*. */
    *(.text.utext_late)
    /* usstop (UNDERTALE only, empty in DELTARUNE): the sound plan worker held idle
       before shutdownAudio's frees (ctr_audio_system.c's end, the CtrReadAhead_shutdown wrap), then the exit trail
       build's provoke test constants. Named outside .text.late.* so the catch-alls leave it here. */
    *(.text.usstop_late)
    /* usstop pad (UNDERTALE only, empty in DELTARUNE): 4 B so the growth of the section above is 96 B, not
       92, and every late symbol after it keeps its cache-line phase; then the svcExitProcess wrap, which comes
       from the same file but has its own section so the pad can sit before it. */
    KEEP(*(.text.usstop_pad))
    *(.text.usstop_exit)
    *(.usstop_keep_text) /* z_leavekeep.c's CtrLeavekeep_ownerKeep: named outside .text.* (its file's catch-all) */
    *(.rodata.usstop_in_text)
    /* asrtext: exact-string PC-height glyph selection. */
    *(.text.late.asrtext)
    /* flowend burst (UNDERTALE only, empty in DELTARUNE): a step's plays past the first four
       start at the frame's audio update (ctr_audio_system.c's end, the vtable's playSound and update entries).
       Named outside .text.late.* so the catch-alls leave it here. */
    *(.text.flowburst_late)
    *(.rodata.flowburst_in_text)
    /* creddodge: the glyph view test with integer compares. */
    *(.text.creddodge_late)
    /* cdid (both games): the instance-by-id lookup's entry-index cache
       (stb_ds.c's end, cdHmgetKey). Named outside .text.late.* so the catch-all above leaves it here. */
    *(.text.cdid_late)
    /* cdbox (UNDERTALE only, empty in DELTARUNE): colline_gm14.h's bbox
       reads from one Collision_computeBBox (vm_builtins.c's end, cdBoxSide). vm_builtins.o is out of the catch-all above, and
       layerfix's input check takes only .text.late.* names from it. */
    *(.text.late.cdbox)
    *(.text.late.colexact)
    /* utbugs4: virtual window position and final picture translation. */
    *(.text.late.utbugs4) *z_utwindow.o(.text .text.*)
    /* tbox (UNDERTALE only; before relprep): the string box fitted to the alignment
       (ctr_renderer.c's end, cdReachBoxLen and the cdReachBox thunk). Named outside .text.late.*. */
    *(.text.tbox_late)
    /* pacebot (both games): with the game on the bottom screen, the
       pacer keeps to the bottom screen's vblanks (ctr_frame_pacer.c's end: the C3D_FrameCounter, gspWaitForEvent,
       gspSetEventCallback, CtrPacer_setGameScreen and CtrPacer_frameEnding wraps). Named outside .text.late.* so the
       catch-alls leave it here. */
    *(.text.pacebot_late)
    /* relprep's code, last (moved from after sandbox, above): cold, and its size follows the release source URL. */
    *(.text.late.relprep)
    *(.text.h1hole.relprep)
    __h1relprep_text_gap_start = ABSOLUTE(.);
    . += __h1relprep_text_gap_start <= /* H1RELPREP_TEXT_LIMIT */ __h1relprep_text_gap_start
         ? ((/* H1RELPREP_TEXT_PHASE */ 0 - __h1relprep_text_gap_start) & 4095) : 0;
    __h1relprep_text_gap_end = ABSOLUTE(.);
    /* flowstream (after relprep, so nothing before it moves; UNDERTALE Old only, empty
       elsewhere): the background refill of plan tiles evicted in play, its reader and page file hooks
       (z_flowstream.c) and its install (ctr_textures.c's end). */
    *(.text.flowstream_late)
    *(.rodata.flowstream_in_text)
    /* Keep the string conversion and binding in their fixed positions. The retired Draw's bytes stay empty
       until the separate layout reclaim so adjacent hot code keeps its phase. */
    __strnum_active = ABSOLUTE(DEFINED(CtrRenderer_chainTrailfront));
    . = __strnum_active ? ALIGN(8) : .;
    __strnum_start = ABSOLUTE(.);
    . += __strnum_active ? 0x2e8 : 0;
    *(.text.strnum_body)
    . += __strnum_active ? 0x354 : 0;
    *(.text.strnum_bind)
    . += __strnum_active ? 0x11b : 0;
    *(.rodata.strnum_slot)
    . += __strnum_active ? 0x1f : 0;
    ASSERT(!__strnum_active || ABSOLUTE(.) == __strnum_start + 0x989, "reserved text slot changed size");
    /* fpsbox: the once-per-second display reading and
       menu restore, and the tail-only flush wrappers (ctr_optmenu.c's fpsboxMenuFlush / fpsboxFlushConsoles), after
       every other late text input so no existing late address moves. */
    *(.text.late.fpsbox)
    *(.text.fpsbox_late)
    /* asgborder (after fpsbox; UNDERTALE only, empty elsewhere): the native body of
       draw_self_border_true, Asgore's sided fire clipped to the box, with its wrapper (z_asgborder.c, aot_table.c's
       aotu_<k>), then anything else of the file. Named outside .text.late.* so the catch-alls leave it here. */
    *(.text.asgborder_late)
    *z_asgborder.o(.text .text.* .rodata .rodata.*)
    /* freebytes phase pad: z_asgborder.o calls aot_late.c's aotStoreSlow, so this pad keeps exitpanic and the code after
       it at their phase. CMake substitutes ASGBORDER_TEXT_PHASE (the wanted address mod 32 here; DELTARUNE: 0 B). */
    *(.text.h1hole.asgborder)
    __asgborder_text_gap_start = ABSOLUTE(.);
    . += __asgborder_text_gap_start <= /* ASGBORDER_TEXT_LIMIT */ __asgborder_text_gap_start
         ? ((/* ASGBORDER_TEXT_PHASE */ 0 - __asgborder_text_gap_start) & /* ASGBORDER_TEXT_MASK */ 31) : 0;
    __asgborder_text_gap_end = ABSOLUTE(.);
    /* exitpanic (after asgborder; both games): the exit-wide heap keep (z_leavekeep.c's
       CtrSvcControlMemory_exitpanic). Named outside .text.* so z_leavekeep.o's catch-all leaves it here. */
    *(.exitpanic_text)
    /* itemfront phase pad: UNDERTALE Old's itemfront keeps its
       console-measured cache-line phase (ifDigits at 0x66e398, phase 24), so the smallest pad
       (0-31 B, zero-filled) puts it there after exitpanic. CMake substitutes ITEMFRONT_TEXT_PHASE (UNDERTALE Old 24;
       other targets, where itemfront is empty: the pad's own start, a 0 B pad). */
    __itemfront_text_gap_start = ABSOLUTE(.);
    . += ((/* ITEMFRONT_TEXT_PHASE */ 0 - __itemfront_text_gap_start) & 31);
    __itemfront_text_gap_end = ABSOLUTE(.);
    /* Preserve the measured room-hook address and the following input. */
    __roommap_active = ABSOLUTE(DEFINED(CtrRenderer_chainItemfront));
    __roommap_body_start = .;
    *(.text.roommap_body)
    *(.rodata.roommap_log)
    . = __roommap_active ? __roommap_body_start + 0xa40 : .;
    *(.text.roommap_hook)
    *(.rodata.roommap_meta)
    *z_room_array.o(.text .text.* .rodata .rodata.*)
    *(.roommap_builtin)
    . = __roommap_active ? __roommap_body_start + 0xc6c : .;
    /* evguard phase pad: UNDERTALE Old's evguard keeps the cache-line
       phase it was measured with on the console (VM_beginEventRunGuard at
       0x66f3b0, phase 16), so the smallest pad (0-31 B, zero-filled) puts it there after itemfront. CMake substitutes
       EVGUARD_TEXT_PHASE (UNDERTALE Old 16; other targets: the pad's own start, a 0 B pad). */
    __evguard_text_gap_start = ABSOLUTE(.);
    . += ((/* EVGUARD_TEXT_PHASE */ 0 - __evguard_text_gap_start) & 31);
    __evguard_text_gap_end = ABSOLUTE(.);
    /* evguard (after itemfront; UNDERTALE only, empty elsewhere): the runner's event runs
       skipping the events of code that starts with a false test of a global (z_evguard.c), then anything else of
       the file. */
    *(.text.evguard_late)
    *z_evguard.o(.text .text.* .rodata .rodata.*)
    /* pacerflt phase pad: UNDERTALE Old's prefilter keeps the
       cache-line phase it was measured with on the console (UtFlames_rectPre at 0x66f6e0,
       phase 0), so the smallest pad (0-31 B, zero-filled) puts it there after evguard. CMake substitutes
       PACERFLT_TEXT_PHASE (UNDERTALE Old 0; other targets: the pad's own start, a 0 B pad). */
    __pacerflt_text_gap_start = ABSOLUTE(.);
    . += ((/* PACERFLT_TEXT_PHASE */ 0 - __pacerflt_text_gap_start) & 31);
    __pacerflt_text_gap_end = ABSOLUTE(.);
    /* pacerflt (after evguard): UtFlames_rectPre, the helix rectangle test's
       far-bullet answer (z_utflames.c). Named outside .text.* so neither the catch-all nor the early z_utflames.o
       line takes it. */
    *(.text_pacerflt_late)
    /* flowhitch phase pad: UNDERTALE Old's flowhitch keeps the
       cache-line phase measured on the console (0x18), so the smallest pad (0-31 B, zero-filled)
       puts it there after pacerflt. CMake substitutes FLOWHITCH_TEXT_PHASE (UNDERTALE Old 24; other targets: the
       pad's own start, a 0 B pad). */
    __flowhitch_text_gap_start = ABSOLUTE(.);
    . += ((/* FLOWHITCH_TEXT_PHASE */ 0 - __flowhitch_text_gap_start) & 31);
    __flowhitch_text_gap_end = ABSOLUTE(.);
    /* flowhitch (after pacerflt; UNDERTALE only, empty in DELTARUNE): a sound
       the linear guard shed plays as a stream until the next room change, and its replays start from a spare
       decoder (ctr_audio_system.c's chain links). Last, so every earlier late function keeps its address. */
    *(.text.flowhitch_late)
    /* flowhitch (after the part above, UNDERTALE only): the musical's first and repeated songs. */
    *(.text.flowhitch4_late)
    /* loadaudio: appended after rev 3m flowhitch; freeze excess load time. */
    *(.text.late.loadaudio)
    /* exitpanic rosacore (after loadaudio; both games): the Rosalina watcher's thread create,
       without the core-1 try the kernel refuses before the app's CPU time limit is set (z_leavekeep.c's
       CtrRosalina_threadCreate). */
    *(.exitpanic_rosa_text)
    /* postkick phase pad (postkick runs every frame): UNDERTALE Old's
       postkick keeps the cache-line phase measured on the console
       (__wrap_Utsw_handleRoomChange at phase 8), so the smallest pad (0-31 B, zero-filled) puts it there
       after rosacore. CMake substitutes POSTKICK_TEXT_PHASE (UNDERTALE Old 8; other targets: the pad's own start,
       a 0 B pad). */
    __postkick_text_gap_start = ABSOLUTE(.);
    . += ((/* POSTKICK_TEXT_PHASE */ 0 - __postkick_text_gap_start) & 31);
    __postkick_text_gap_end = ABSOLUTE(.);
    /* postkick (after rosacore and before labcut; UNDERTALE only, empty elsewhere):
       main.c's end-of-frame instance pass held until the GPU has the frame (z_postkick.c), then anything else
       of the file. */
    *(.text.postkick_late)
    *z_postkick.o(.text .text.* .rodata .rodata.*)
    /* labcut: append LAST, after all selected player-facing units. */
    *(.text.late.labcut)
    /* utrect (after labcut; UNDERTALE only, empty elsewhere): the filled-rectangle script's
       builtin and Utgap_registerAll's wrap that registers it (z_utrect.c), then its constants and anything else of the
       file. Named outside .text.late.* so the catch-all above leaves it here. */
    *(.text.utrect_late)
    *(.rodata.utrect_in_text)
    *z_utrect.o(.text .text.* .rodata .rodata.*)
    /* freebytes H1 (UNDERTALE Old only; last): the loading-screen functions the H1 holes had no room for, so that
       the loading screen still gives at least 4096 B (its end pad, above, moves the code after it by -4096 B).
       Late code added after this line moves nothing hot. Empty elsewhere. */
    *(.text.h1hole.end)
    /* uttc (after freebytes' end pieces; UNDERTALE only, empty elsewhere): the tile pre-filter at
       runner.c's end (uttcDrawTileRun, uttcBuild) and its constants (runner.o is excluded
       from the catch-all above). Last, so no earlier late function moves. */
    *(.text.late.uttc)
    *(.rodata.uttc_in_text)
    /* knightgpu (DELTARUNE New only, empty elsewhere): tiled draws' tile quads out of view
       culled and held additive passes made a texture tile at a time (ctr_renderer.c's end). Named outside .text.late.*
       so ctr_renderer.o's own late line above leaves it here. */
    *(.text.knightgpu_tiled_late)
    /* knightgpu (after the tiled draws; DELTARUNE New only, empty elsewhere): blend and fog calls held while a batch
       is open, their check stubs and the stubs' table (ctr_renderer.c's end). */
    *(.text.knightgpu_lazy_late)
    *(.rodata.knightgpu_lazy_in_text)
    /* depthmove (DELTARUNE only, empty in UNDERTALE): automatic depth layers' element lists as
       deques: runner.o's Depthmove_free (z_depthmove.h; runner.o is out of the catch-all, and layerfix's input check
       needs its late name), then z_depthmove.c, its constants and out-of-line copies. z_depthmove.c's code is named
       outside .text.late.* so the catch-all leaves it here. Its message string, then dmRegrowTail (placed after
       the first rows to keep their addresses). */
    *(.text.late.depthmove)
    *(.text.depthmove_late)
    *(.rodata.depthmove_late)
    *(.text.depthmove_late_tail)
    *z_depthmove.o(.text .text.* .rodata .rodata.*)
    /* knightgpu (DELTARUNE New only, empty elsewhere): the eager blend and fog
       setters with citro3d's state written straight into the command buffer, and their table (ctr_renderer.c's end).
       Inside .late.text, never an output section of its own (docs/3ds-hardware.md). */
    *(.text.knightgpu_texenv_late)
    *(.rodata.knightgpu_texenv_in_text)
    /* knsurf (last; DELTARUNE New only, empty elsewhere): strips appended to their live surface batch
       (ctr_renderer_knsurf.inc). Inside .late.text, never in an output section of its own: a separate output section
       after .late.text left the 3dsx with an absolute relocation on an instruction word, and the loader refused the
       ROM (docs/3ds-hardware.md). Only ld's ARM-to-Thumb veneer (____wrap_Crispart_drawTexture_from_arm, one
       caller, caDraw), which ld puts after the last code input, moves. fpsbox's
       .text.fpsbox75zm_veneer later retains that entry explicitly, as caDraw is reached during real drawing. */
    *(.text.knsurf_late)
    /* exitpanic argbind (after knsurf; DELTARUNE only, empty in UNDERTALE): argui's per-load
       pointers emptied at a chapter's unload and set at its texture set-up and session start (z_argbind.c). Code
       only: ld puts its ARM-to-Thumb veneer after the block's last code, and the word 8 B after that veneer must stay
       reserve padding (3dsxtool writes a relocation there), so its names go to late rodata (.rodata.argbind_late). */
    *(.text.argbind_late)
    /* creddodge pop (last; UNDERTALE only, empty elsewhere): aotSitePop's builtin
       write through an instance id (vm.c's end, cdPop). Named outside .text.late.* so the catch-all above leaves it
       here; last, so no other late function moves. */
    *(.text.cdstep_late)
    /* knightgpu A (DELTARUNE New only, empty elsewhere): bank A compaction, its moves and the
       promotion after (ctr_renderer.c's end, ctr_memory.c's end). Last in .late.text, after argbind and cdPop, so
       no earlier late function moves; only ld's ARM-to-Thumb veneer, which follows the last code input, moves. */
    *(.text.knightgpu_compact_late)
    /* dprank (last; both games): drawPassFind, the draw pass's one responder read at its
       recorded draw rank before the scan (runner.c's drawPassFirst calls it, padded to its old size). runner.o is
       out of the catch-all above. Last in .late.text, after knightgpu, so no earlier late function moves; only
       ld's ARM-to-Thumb veneer, which follows the last code input, moves. */
    *(.text.late.dprank)
    /* creddodge presize (last, after knightgpu and dprank; UNDERTALE only, empty elsewhere):
       a new instance's selfVars capacity (colline_gm14.c's end). Named outside .text.* so colline_gm14.o's line above
       leaves it here. */
    *(.cdcap_late)
    /* benchcut (last, after creddodge presize; both games; bench only): the sweep's alive test by its cached
       object index, its attack label described only when a read changes (ctr_benchmark.c's end), and a kept set
       whose source has no instance failing without its error text (bench_script.c's end). Named outside
       .text.late.* so no catch-all above takes it; last, so no earlier late function moves. */
    *(.text.benchcut_late)
    /* creddodge (placed last; UNDERTALE only, empty elsewhere): Smart's
       premultiplied text colour, out of utxEmitPageRegion so that its slot keeps 2504 B (ctr_renderer.c's end). */
    *(.text.cdtail_late)
    /* codeclose textcase (after creddodge D2'; UNDERTALE Old only, empty elsewhere): the dialogue script's
       case-table front, its table read and its prefetchRoom link (z_textcase.c), then its constants (in late text:
       UNDERTALE Old's late constants are short). Named outside .text.late.* so the catch-all above leaves it here;
       last, so no earlier late function moves. */
    *(.text.codeclose_case_late)
    *(.rodata.codeclose_case_in_text)
    *z_textcase.o(.text .text.* .rodata .rodata.*)
    /* codeclose writerfirst (UNDERTALE Old writerfront builds only, empty elsewhere): the
       wrapper that gives a writer's first Draw writerfront's front, its prefetchRoom link (z_writerfirst.c) and vm.c's
       VM_aotBoundFn, then its constants and that file's out-of-line copies of header functions. Named outside
       .text.late.* so the catch-all above leaves it here; last, so no earlier late function moves. */
    *(.text.codeclose_wf_late)
    *(.rodata.codeclose_wf_in_text)
    *z_writerfirst.o(.text .text.* .rodata .rodata.*)
    /* sndcut (placed last; UNDERTALE only, empty elsewhere): stopSound's late copy, a free
       voice skipped without voiceLive's call (ctr_audio_system.c's end). Named outside .text.late.* so no catch-all
       above takes it; last, so no earlier late function moves. */
    *(.text.sndcut_late)
    KEEP(*(.rodata.sndcut_in_text)) /* sndcutKeep: no code refers to it */
    /* drpix (last, Old DELTARUNE): resolve native colour geometry and guard compact surface sampling.
       Named outside .text.late.* so ctr_renderer.o's earlier catch-all leaves it here, inside .late.text. */
    *(.text.drpix_late)
    /* inflight (last, after sndcut and drpix; UNDERTALE only, empty elsewhere): a
       burst play missing a sound whose read is on its way leaves the deferred voices deferred (ctr_audio_system.c's
       end). */
    *(.text.inflight_late)
    /* omegaflowey L2 (after inflight; UNDERTALE Old only, empty elsewhere): the sound plan's stream
       scene, its sounds marked to stream for the room (z_utsfx.c's usPreloadOld, ctr_audio_system.c's end), then its
       log line. Named outside .text.late.* so no catch-all above takes it; last, so no earlier late function moves. */
    *(.text.omegaflowey_late)
    *(.rodata.omegaflowey_in_text)
    /* utburst (last, after drpix, inflight and omegaflowey; UNDERTALE only, empty elsewhere):
       Omega Flowey's vine Create without its sound scripts' frames and the burst's held sound calls (z_utburst.c,
       bound by gmlaot.py's UTF_NATIVE through aot_table.c's wrappers), ctr_audio_system.c's CtrAudio_burstDeferAll,
       then z_utburst.o's constants and anything else of the file. Named outside .text.late.* so no catch-all above
       takes it; last, so no earlier late function moves. */
    *(.text.utburst_late)
    *z_utburst.o(.text .text.* .rodata .rodata.*)
    /* flowerhw D'+E (after utburst; DELTARUNE New only, empty elsewhere in release):
       tower cuts 6, 7 and 7d (vine_new_retain.inc). Last in .late.text, so no earlier late function moves; only
       ld's ARM-to-Thumb veneer, which follows the last code input, moves. Code only: ld puts the veneer after the
       last code input, and a constant after it would sit on the 3dsxtool veneer + 8 relocation (argbind, above),
       so the strings go to late rodata (.rodata.flowerhw_late). */
    *(.text.flowerhw_late)
    *(.text_flowerhw_tail)
    /* knightgpu (between the flowerhw parts, before flowerhw's tshare; DELTARUNE
       New only, empty elsewhere): tiles' copies in VRAM given up only when that makes room (ctr_renderer.c's end).
       Named outside .text.late.* so ctr_renderer.o's own late line above leaves it here. */
    *(.text.knightgpu_sy_late)
    /* FC makes SY larger (kgYieldMirrors gives FC's copies up first): the smallest pad (0-31 B) that puts FC's code
       on the cache-line phase it had before. CMake substitutes KGSY_TEXT_PHASE. */
    __kgsy_text_gap_start = ABSOLUTE(.);
    . += ((/* KGSY_TEXT_PHASE */ 0 - __kgsy_text_gap_start) & 31);
    __kgsy_text_gap_end = ABSOLUTE(.);
    /* knightgpu FC (after SY, before flowerhw tshare; DELTARUNE New only, empty elsewhere): tiles' copies in gaps a
       room's wanted VRAM can't use (ctr_renderer.c's and ctr_memory.c's ends). Named outside .text.late.*. */
    *(.text.knightgpu_fc_late)
    /* FC rev 2's own code (.text.knightgpu_fc_late_fc2), after kgfcBeginFrame, and its vramMemAlign links, a section
       each (dropped where nothing calls vramMemAlign). */
    *(.text.knightgpu_fc_late_*)
    /* Then the smallest pad (0-31 B) that puts flowerhw tshare's code and ld's veneer after it on the
       cache-line phase they had before. CMake substitutes KGFC_TEXT_PHASE. */
    __kgfc_text_gap_start = ABSOLUTE(.);
    . += ((/* KGFC_TEXT_PHASE */ 0 - __kgfc_text_gap_start) & 31);
    __kgfc_text_gap_end = ABSOLUTE(.);
    /* flowerhw tshare (after knightgpu FC; DELTARUNE New only, empty elsewhere): cut 3's shared
       depth texture waits for VRAM at step 0 instead of backing off (vine_new_retain.inc's end; vrTowerDraw's call target
       only). Named outside .text.late.* so ctr_renderer.o's catch-all above leaves it here; last, so no earlier late
       function moves; only ld's ARM-to-Thumb veneer, which follows the last code input, moves. */
    *(.text.tshare_late)
    /* restartexact (after flowerhw tshare; both games): game_restart as the PC runner does it (runner.c's end; runner.o
       is out of the catch-alls above). */
    *(.text.late.restartexact)
    /* racefix (after restartexact): the save writer's retry and the end of "Saving failed" once every
       lost save file is saved again (ctr_file_system.c's end). */
    *(.text.racefix_late)
    /* audofix (both games): the options menu's hold
       unpauses its own sound, time away (HOME, sleep, Rosalina) in a load window isn't load time
       (UNDERTALE, ctr_loadaudio_mix.inc's end), soundLength keeps a small WAV's blob while a stream reads it, a
       pending seek clears its stream's channel only while the stream still owns it, and a played-out stream's
       context is freed before a live stream is stopped for one (ctr_audio_system.c's end). Named outside
       .text.late.* so no catch-all above takes it; last, so no earlier late function moves. */
    /* audpar: split only the existing tail helpers to retain their original order and bytes. */
    *(.text.audofix_late .text.audofix_late_dsp .text.audofix_late_boundary)
    /* hitbox (last, after audofix; both games, UNDERTALE's path only does work): a
       non-precise sprite's stored collision mask kept at load (DataWin_sep0Masks) and GMS 1.4's sprite_collision_mask
       (collision_gm14.c's end), then its builtin name. Named outside .text.* so collision_gm14.o's line above leaves
       it here; last, so no earlier late function moves. */
    *(.hitbox_late)
    *(.rodata.hitbox_in_text)
    /* utring (last, after hitbox; UNDERTALE Old only, empty elsewhere): Omega Flowey's ring boss's
       Create (z_utring.c, bound by gmlaot.py's UTF_NATIVE through aot_table.c's wrapper, which is here too), the
       wrapper's operand table, then z_utring.o's constants and anything else of the file. Last, so no earlier late function moves. */
    *(.text.utring_late)
    *(.text.utring_ops)
    *(.utring_sw)
    *z_utring.o(.text .text.* .rodata .rodata.*)
    /* btlentry (last, after utring; UNDERTALE Old only, empty elsewhere): a battle group's planned tiles
       read on the reader during the encounter animation (z_btlentry.c). Named outside .text.late.* so no catch-all
       above takes it. A fixed 7,428 B slot (4,040 B used here, with room for about 3 KB more),
       so its in-place growth no longer moves the late code after it; on UNDERTALE Old only, empty elsewhere, no
       pad. The pad is a declared gap (__btlentry_text_gap_*, zero fill) so check_smoothux_layout names it
       (SLOT_PADS); outgrowing the slot fails the link (the location counter cannot move backwards). */
    __btlentry_late_start = .;
    *(.text.btlentry_late)
    *(.rodata.btlentry_in_text)
    __btlentry_text_gap_start = ABSOLUTE(.);
    . = . > __btlentry_late_start ? __btlentry_late_start + 7428 : .;
    __btlentry_text_gap_end = ABSOLUTE(.);
    /* titandiag (build.sh's titandiag word only, never a release): the Titan CPU recorder
       (z_titandiag.c) and its constants. */
    *(.text.titandiag_late)
    *(.rodata.titandiag_in_text)
    *z_titandiag.o(.text .text.* .rodata .rodata.*)
    /* titancpu L1 (DELTARUNE New only, empty elsewhere): lazy surface hand-off splits
       (vine_titancpu.inc, through vine_old_parent.py's routing). Named outside .text.late.* so that ctr_renderer.o's
       catch-all above leaves it here. */
    *(.text.titancpu_late)
    /* titancpu L4 (DELTARUNE New only, empty elsewhere): path_add_point growth
       (VMBuiltins_titanPathAddPoint, vm_builtins.c's end; vm_builtins.o is out of the catch-all above). */
    *(.text.late.titancpu)
    /* titancpu (last; DELTARUNE New only, empty elsewhere): typed regions' draw_surface_part
       draws (vine_titancpu.inc's Titan_stripDraw, ctr_natsurf6.c's Titan_ns6PassesDraw), after every other late
       function so that none of them moves. KEEP: in knightgpu dspe builds only Titan_stripDrawDspe (at the
       dspe tail) calls it, outside the Knight and Titan rooms (its room gate), and before that gate nothing did: kept,
       every later late function stays at its address, whatever calls it. */
    KEEP(*(.text.titancpu_tail))
    /* redpix: UT cold tile conversion only; original converter keeps its slot. */
    *z_redpix.o(.text.late.redpix)
    /* pacerflush (last, after redpix; both games): main's consoles write-back, the top
       screen's at the frame's end with the game below (z_pacerflush.c). Named outside .text.late.* so no
       catch-all above takes it; last, so no earlier late function moves. */
    *(.text.pacerflush_late)
    /* fpsbox (after pacerflush; its block grows in place, so anything late after it (audofix_feed)
       needs its exact layout re-run whenever fpsbox changes):
       final-pixel counter composition, after every existing input. */
    *(.text.fpsbox75zm_veneer)
    *(.text.fpsbox75zm_late)
    /* KEEP (gspswap): UNDERTALE no longer reads fps75Morton, so --gc-sections dropped its 8 B and moved
       audofix_feed and every later late input by -8 B. Kept for layout stability. */
    KEEP(*(.rodata.fpsbox75zm_late))
    /* audofix drone (UNDERTALE): a looping stream of a sound whole in the SFX cache reads the cached copy
       (ctr_audio_system.c's end); its own name, after audofix's, so none of those moves. The load play-through (in
       ctr_loadaudio_mix.inc's end) is in the same section. Then its log line. */
    *(.text.audofix_feed)
    *(.rodata.audofix_in_text)
    /* dlghold (after audofix_feed; both games): a menu handoff ends the dialogue hold
       (z_dlghold.c). On DELTARUNE New, Crisp art's ARM entry stays fpsbox's retained one
       (.text.fpsbox75zm_veneer, above; z_crispart.c names it): dlghold adds no entry of its own. */
    *(.text.late.dlghold)
    /* flowerhw L2 (last, after dlghold; DELTARUNE New only, empty elsewhere): the phase plan's
       eviction, which drops the wanted marks of the tiles it took (z_phaseplan.c's ppEvict). Named outside .text.*
       so z_phaseplan.o's catch-all above leaves it here; last, so no earlier late function moves. Crisp art's
       ARM entry is fpsbox's retained one (above), not an ld veneer after the last input, so nothing else moves. */
    *(.text_flowerhw_l2)
    /* omegaflowey bubbleread (after flowerhw L2; UNDERTALE only, empty elsewhere): the font-verdict
       chain's link that reads bubbleclip's bubble table in the room change (z_smalltext.c's end). Named outside .text.*
       so z_smalltext.o's line above leaves it here; last, so no earlier late function moves. */
    *(.omegaflowey_bubbleread)
    /* omegaflowey ofloader (after bubbleread; UNDERTALE only, empty elsewhere): the audio loader's
       kept-open files (z_ofloader.c), then its log lines. Named outside .text.* and .rodata.*: no catch-all takes them. */
    *(.omegaflowey_ofloader)
    *(.omegaflowey_ofloader_ro)
    /* ctrlui (after omegaflowey ofloader; both games): the options menu's Controls page
       (ctr_ctrlui.c), then its constants. Named outside .text.late.* so no catch-all above takes them; last, so no
       earlier late code moves. */
    *(.text.ctrlui_late)
    *(.rodata.ctrlui_in_text)
    /* ctrlui open (last, after the Controls page's constants; both games): CtrCtrlui_openPage, the screens' open's end
       (ctr_ctrlui.c). Its own section, so the page's code and constants above keep their addresses. */
    *(.text.ctrlui_open)
    /* GPU kick (last, after ctrlui open; DELTARUNE New only, empty
       elsewhere): every earlier late function keeps its address. */
    *(.text.cheaplevers_kick_late)
    /* omegaflowey (last, after the GPU kick; UNDERTALE only, empty elsewhere): the early destroy of
       bullets inactive for good (z_offkill.c's OffKill_doomed), then its constants. Named outside .text.* and
       .rodata.* so z_offkill.o's line above leaves them here; last, so no earlier late code moves. */
    *(.omegaflowey_ifg)
    *(.omegaflowey_ifg_ro)
    /* omegaflowey (UNDERTALE Old only, empty elsewhere; placed before the repack test sections): the preload link that asks
       for a planned compressed sound effect's decode at the room change (ctr_audio_system.c's end, flamePreload). Named
       outside .text.* so no catch-all above takes it; appended, so no earlier late code moves. */
    *(.omegaflowey_flame)
    /* flowerhw sun (before the repack test sections; DELTARUNE New only, empty elsewhere): the phase plan's detection
       of its next phase and its readied set (z_phaseplan.c's ppNextDrawn, ppNoteReadied). A section of its own so that
       ppEvict keeps its address; appended, so no earlier late code moves. Crisp art's ARM entry is fpsbox's retained
       one (above), not an ld veneer after the last input, so nothing else moves either. */
    *(.text_flowerhw_sun)
    /* gsfix (after flowerhw sun, before the repack test sections; both games, UNDERTALE's a stub):
       the game's screen target makes VRAM room instead of aborting (ctr_renderer.c's end, and main.c's
       CtrScreens_menuOnShown), then its constants. Named outside .text.late.* so no catch-all above takes them;
       appended, so no earlier late code moves. */
    *(.text.gsfix_late)
    *(.rodata.gsfix_in_text)
    /* sharebuf (after gsfix, before the repack test sections; DELTARUNE New
       only, empty elsewhere): surfaces that share one buffer (ctr_renderer_sharebuf.inc). Named outside .text.late.*
       (ctr_renderer.o's catch-all); appended, so no earlier late code moves. */
    *(.text.sharebuf_late)
    /* savefail (after gsfix and sharebuf, both games): ctr_optmenu.c's
       CtrOptmenu_saveWarn, main.c's SAVE FAILED line kept off an open options menu.
       Appended, so no earlier late code moves. */
    *(.text.savewarn_late)
    /* flowerhw cold (after savefail, before the repack test sections; DELTARUNE New only): the
       first room after a save or chapter load finishes its seed (z_drresid.c's CtrRoomload_prefetchRoom wrap), then its
       constants. Named outside .text.* and .rodata.* so z_drresid.o's line above leaves them here; appended, so no
       earlier late code moves. */
    *(.text_flowerhw_cold)
    *(.flowerhw_cold_ro)
    /* drhitbox (after flowerhw cold, before the repack test sections; DELTARUNE only):
       the retained-bbox branch and the collision corrections. Own names bypass earlier catch-alls. */
    *(.text.late.drhitbox_bridge)
    *z_drhitbox.o(.text .text.*)
    /* sharebuf G2 (after drhitbox, before the repack test sections; DELTARUNE
       New only, empty elsewhere and in build.sh sharebuf=g1): the dirty-band clears (ctr_renderer_sharebuf_g2.inc).
       Appended, so G1 and everything before keep their addresses (check_sharebuf_layout.py --g2). */
    *(.text.sharebuf_g2_late)
    /* flowerhw stfix (after sharebuf, before the repack test sections; DELTARUNE New only,
       empty elsewhere): smalltext's room-change wrapper, which puts its outer table on a renderer once
       (z_smalltext_dr.c). Named outside .text.* so z_smalltext_dr.o's line above leaves it here; appended, so no
       earlier late code moves. */
    *(.text_flowerhw_stfix)
    /* knightgpu dspe (after flowerhw stfix, before the repack test sections; DELTARUNE New only,
       empty elsewhere and in knightgpu-dspe=off builds): typed regions' draw_surface_part_ext calls
       (Knight_scalarSurfacePartExt and its bound test, vm_builtins.c's end; vm_builtins.o is out of the catch-all
       above), then their draw session (vine_titancpu.inc's Knight_stripDrawExt, named outside .text.* so
       ctr_renderer.o's catch-all leaves it here). Appended, so no earlier late code moves. */
    *(.text.late.knightgpu_dspe)
    *(.text_knightgpu_dspe)
    /* g2log (after knightgpu dspe, before the repack test sections; DELTARUNE New
       only, empty elsewhere and in build.sh sharebuf=g1): sharebuf G2's clears line, once a room visit and only when a
       clear was saved (ctr_renderer_sharebuf_g2.inc's sbLogClearsRoom). Named outside .text.* so ctr_renderer.o's
       catch-all leaves it here; appended, so no earlier late code moves. */
    *(.text_titancpu_g2log)
    /* dofl (after g2log, before the repack test sections; DELTARUNE
       only, empty in UNDERTALE, whose ofloader sits above): the audio loader's kept-open files (z_ofloader.c), then
       its log lines. Named outside .text.* and .rodata.*: no catch-all takes them. */
    *(.titancpu_dofl)
    *(.titancpu_dofl_ro)
    /* KM (appended after titancpu dofl, the last late text before it, and placed
       before the repack test sections; DELTARUNE New only, empty elsewhere): the GPU kick's chain, gate and
       frame-end hold (ctr_gpu_kick5.inc, ctr_gpu_kick5_renderer.inc). The older .text.cheaplevers_kick_late
       above keeps its place and size; its exports branch here. Appended, so no earlier late code moves. */
    *(.text.pacer_km5_late)
    /* pacer (after KM, before the repack test sections; UNDERTALE Old only, empty elsewhere): the
       Vorbis codebook share (ctr_audio_system.c's end) and its constants. Own names bypass every catch-all; appended,
       so no earlier late code moves. */
    *(.pacer_share)
    *(.pacer_share_ro)
    /* weirdshd pinwheel (after pacer C3, before the repack test sections; DELTARUNE New only,
       empty elsewhere): the pinwheel renderer (ctr_pinwheel.inc, ctr_pinwheel_fast.inc) and its in-text
       table. Own names bypass every catch-all; appended, so no earlier late code moves. */
    __weirdshd_pinwheel_start = ABSOLUTE(.);
    *(.rodata.weirdshd_pinwheel_in_text)
    *(.text.weirdshd_pinwheel_late)
    __weirdshd_pinwheel_end = ABSOLUTE(.);
    /* flowerhw vrgen (after weirdshd pinwheel, before the repack test sections; DELTARUNE
       New only, empty elsewhere): the tower code forgets a renderer when it goes (vine_new_retain.inc's
       Vine_rendererGone, through vine_old_observer_compile.py's routing of screensDestroy's tail call). Named outside
       .text.* so ctr_renderer.o's catch-all leaves it here; appended, so no earlier late code moves. */
    *(.text_flowerhw_vrgen)
    /* titancpu_lf (after vrgen, before the repack test sections; DELTARUNE New
       only, empty elsewhere): the fountain mesh's copy with tile reuse and the clip skip (vine_titancpu_lf.inc's
       Titan_lfMeshRegion, through vine_old_observer_compile.py's routing of fountainMeshRegion's two callers; the
       old body keeps its place in .text.late.pillar). Named outside .text.* so ctr_renderer.o's catch-all leaves it
       here; appended, so no earlier late code moves. */
    *(.text_titancpu_lf)
    /* omegaflowey pcorder (placed after titancpu and before the repack test
       sections; UNDERTALE only, empty in DELTARUNE): utkDrawRoom's mid-pass step in GameMaker 1.4's order (runner.c's
       end). Named outside .text.* so runner.o's lines above leave it here; appended, so no earlier late code moves. */
    *(.text_omegaflowey_pcorder)
    /* utlife (after the omegaflowey sections, before the repack test sections; UNDERTALE
       only, empty in DELTARUNE): Outside Room's inclusive compatibility bounds. Appended, so no earlier late code
       moves. */
    *(.text.late.utlife)
    /* spdmemo (after utlife A, before the repack test
       sections; both games): the speed/direction memo in front of Instance_computeSpeedFromComponents
       (z_spdmemo.c, reached through --wrap).
       Named outside .text.late.* so the catch-alls leave it here; appended, so no earlier late code moves. */
    *(.text_spdmemo)
    /* ofpoll (after spdmemo, before the repack test sections; both games):
       CtrOpenFiles_poll's check of the keepers without the lock (ctr_open_files.c's end, reached through --wrap).
       Named outside .text.* so the catch-alls leave it here; appended, so no earlier late code moves. */
    *(.text_ofpoll)
    /* glyphsafe (after ofpoll; both games): the check that argui's text has
       every font page and tile it reads (z_glyphsafe.c, reached through --wrap), then that file's out-of-line
       copies of header functions (none expected). Named outside .text.late.*; appended, so no earlier late code
       moves. */
    *(.text_glyphsafe)
    *z_glyphsafe.o(.text .text.* .rodata .rodata.*)
    /* inisafe (after glyphsafe, before the repack test sections; both games): the
       INI cache drop in front of every builtin that changes a file (z_inisafe.c, reached through --wrap), then its
       constants, then that file's out-of-line copies of header functions (none expected). Named outside
       .text.late.* so the catch-alls leave it here; appended, so no earlier late code moves. */
    *(.text_inisafe)
    *(.rodata.inisafe_in_text)
    *z_inisafe.o(.text .text.* .rodata .rodata.*)
    /* dndrel (after inisafe; UNDERTALE, empty in DELTARUNE): the relative
       action_set_motion and Hitbox_registerAll's wrap (z_dndrel.c, reached through --wrap), its names, then that
       file's out-of-line copies of header functions; appended. */
    *(.text_dndrel)
    *(.rodata.dndrel_in_text)
    *z_dndrel.o(.text .text.* .rodata .rodata.*)
    /* bakkeep (after dndrel; both games): CtrSafeSave_forgetBackup's wrap
       (z_bakkeep.c, reached through --wrap), then that file's out-of-line copies of header functions; appended. */
    *(.text_bakkeep)
    *z_bakkeep.o(.text .text.* .rodata .rodata.*)
    /* gdretry (after bakkeep; both games): z_gamedir.c's
       failed settings.ini write kept owed and tried again at the exit (gdWritten, gdNotWritten, which gdSaveNow calls
       in place of logInfo, and gdOwedAtExit with gdStopWorker), and the listing-off hook (gdLogInfo,
       gdKeepOn, and its branches gdKeepPaths and gdKeepRecover). Named outside .text.late.*, so
       z_gamedir.o's rule above leaves it here; appended, so no earlier late code moves. */
    *(.text_gdretry)
    /* symkeep (after bakkeep; UNDERTALE, empty in DELTARUNE): the symverdict
       link's wrap that gives symmetric halving's copy array its whole capacity while it is empty, CtrArray_add's
       that draws the batches before that array grows, the caps link's that names the renderer (z_symkeep.c,
       reached through --wrap), then that file's out-of-line copies of header functions; appended. */
    *(.text_symkeep)
    *z_symkeep.o(.text .text.* .rodata .rodata.*)
    /* credfail (after symkeep; UNDERTALE, empty in DELTARUNE): CtrLegalui_open's
       wrap that says on the Credits page when it has no credits (z_credfail.c, reached through --wrap), its text,
       then that file's out-of-line copies of header functions; appended. */
    *(.text_credfail)
    *(.rodata.credfail_in_text)
    *z_credfail.o(.text .text.* .rodata .rodata.*)
    /* sleepflush (after gdretry; both games): the APT hook that flushes the
       save queue on sleep and HOME, and main.c's CtrFileSystem_create/destroy wraps (z_sleepflush.c, reached through
       --wrap), then that file's out-of-line copies of header functions (none expected); appended. */
    *(.text_sleepflush)
    *z_sleepflush.o(.text .text.* .rodata .rodata.*)
    /* sleepflush, second part (both games): the deadline log line's named arrays
       (z_sleepflush.c; not a mergeable string section, so no earlier late string folds into them), then the bounded
       flush (ctr_file_system.c's CtrFileSystem_flushBy, z_sleepflush.c's sleepflushBounded). After the first part,
       which keeps its bytes but the hook's call target. Appended. */
    *(.rodata_sleepflush)
    *(.text_sleepflush_r2)
    /* auditfixh (after dndrel; UNDERTALE only): the menu's caps query under the state hash. */
    *(.text.late.auditfixh)
    /* wrapfix (after credfail; UNDERTALE, empty in DELTARUNE): draw_text_ext's
       copy whose wrap keeps a too-wide word whole, and UtKill_registerAll's wrap that registers it (z_wrapfix.c,
       reached through --wrap), its name, then that file's out-of-line copies of header functions; appended. */
    *(.text_wrapfix)
    *(.rodata.wrapfix_in_text)
    *z_wrapfix.o(.text .text.* .rodata .rodata.*)
    /* overlayread (after sleepflush's second part; both games): the overlay file system's checked
       whole-file readers and the OverlayFileSystem_create wrap (z_overlayread.c, reached through
       -Wl,--wrap=OverlayFileSystem_create), then its one message (a named array, not a mergeable string). Appended. */
    *(.text_overlayread)
    *(.rodata_overlayread)
    *z_overlayread.o(.text .text.* .rodata .rodata.*)
    /* overlayread, second part: ctr_file_system.c's CtrFileSystem_readStrict, readWhole for
       z_overlayread.c's CtrFileSystem_readWhole (readSaveFile's and readIndexed's whole-file read). Appended. */
    *(.text_overlayread_fs)
    /* credclip (after wrapfix; UNDERTALE, empty in DELTARUNE): the menu font
       painter's wrap that kept the Credits roll's rows outside its window black (z_credclip.c; retired by credroll
       below, it keeps its slot as credclipRetired_text, never called), then that file's out-of-line copies of header
       functions; appended. KEEP: nothing refers to the retired wrap, and the slot must keep its bytes. */
    KEEP(*(.text_credclip))
    *z_credclip.o(.text .text.* .rodata .rodata.*)
    /* codeverify (after credclip, before the repack test sections; UNDERTALE Old
       only, empty elsewhere): rename's wrap, which reads the bytecode file back on the boot that writes it, the
       move's hook that names that file (z_btlentry.c's end), then its mode string ("rb"). Named outside
       .text.late.*; appended. */
    *(.text_codeverify)
    *(.rodata.codeverify_in_text)
    /* legalheld (after codeverify; both games): the wrap of
       CtrLegalui_update that keeps a held key repeating past 255 frames (ctr_legal.c's end). Named outside
       .text.late.*; appended, so CtrLegalui_update keeps its size. */
    *(.text_legalheld)
    /* argcrashfix (after legalheld; both games): the crash screen's
       painter with the look-ahead wrap and the pixel bound (z_argcrash.c's end; the gate is .text_argcrashgate,
       after dlgtop). Named outside .text.late.*; appended, so .text.late.argcrash keeps its size and every symbol its
       place. */
    *(.text_argcrashfix)
    /* utfade (after overlayread's second part; UNDERTALE only, empty in DELTARUNE): a door's room change
       shows black while the room loads: the room change link (z_utfade.c) and the pacer's black (ctr_frame_pacer.c's
       end), then z_utfade.c's out-of-line copies of header functions (none expected). Its two object names are late
       constants (.rodata.utfade_late). Appended. */
    *(.text_utfade)
    *z_utfade.o(.text .text.*)
    /* datarefuse (after argcrashfix; UNDERTALE only, empty in DELTARUNE): main.c's
       data-version notice (z_datarefuse.c, reached through a compile definition on main.c). Only a
       44 B slot is here: a branch to the code in .text_datarefuse_warn, after GOG's below, so GOG's late code
       keeps its addresses. */
    *(.text_datarefuse)
    /* gogut (GOG UNDERTALE only, empty in every Steam and DELTARUNE build):
       GOG's own late code (z_gogut.c, ctr_renderer.c's Smart texel and font-folder helpers, ctr_pixgrid.c's
       data check), then its constants. It must not sit
       ahead of the freebytes holes and the other fixed gaps whose ends come from the Steam layout:
       5,146 B there push relprep and asgborder past their limits, and GOG UNDERTALE does not link on
       the Old 3DS. Here, after every fixed hole, the layout up to the holes is Steam's; GOG's two extra late pages
       take the code. Named .text_gogut, outside .text.late.*, so no catch-all or per-file late line takes it first
       (tools/release/test_gogut_late_order.py pins both). Later appends go AFTER this block:
       dlgtop and utfade A follow it, so code put above it would move them in Steam builds and every GOG late
       symbol in GOG builds. New code appends at the end of late text, before the repack test pair, and adds
       its input to test_gogut_late_order.py's AFTER_GOGUT (or AFTER_GOGUT_OWNERS for a per-object catch-all). In
       GOG builds the inputs after this block sit gogut's size later than in Steam; nothing before it moves. */
    *(.text_gogut)
    *(.rodata.gogut_in_text)
    /* dlgtop UT-only cold loading helpers, after all release inputs. */
    *(.text.late.dlgtop)
    *(.rodata.late.dlgtop)
    /* utfade (placed after dlgtop, the last release input; UNDERTALE Old only, empty elsewhere):
       a door's destination read during its fade-out (z_btlentry.c's end), then its object names and log lines. Named
       outside .text.late.* and .rodata.* so no catch-all takes them; appended, so no earlier late code moves. */
    *(.text_utfadea)
    *(.rodata.utfadea_in_text)
    /* datarefuse warn (after gogut and utfade A; UNDERTALE only, empty in DELTARUNE): the data.win warning, the
       crash and hang reports' UNSUPPORTED line and the offkill bypass (z_datarefuse.c; its old slot is above). After
       GOG's code so every GOG late address stays; its address differs between Steam and GOG builds. */
    *(.text_datarefuse_warn)
    *z_datarefuse.o(.text .text.*)
    /* rosabl (after the datarefuse warn; both games): the Rosalina watcher's
       buttons through the combo's hold and the app's bottom power-off that the hold keeps back (z_rosabl.c, reached
       through names CMakeLists.txt changes in ctr_rosalina.c and ctr_screens.c), then that file's out-of-line copies
       of header functions and its constants; named outside .text.late.*, so the catch-alls leave it here. After
       GOG's block (AFTER_GOGUT); appended, so every earlier late symbol keeps its place. */
    *(.text_rosabl)
    /* dimlight: do not consume this object's new .text.late.dimlight getter.
       Shipped Old/New maps have only .rodata here; retain internal header helpers explicitly. */
    *z_rosabl.o(.text .text.__* .rodata .rodata.*)
    /* thinart r4: reviewed private EX-entry artwork, appended after landing inputs. */
    *(.text.late.thinart)
    /* Save-provided room-name bounds helper and its
       fallback string, in code space so the late-rodata reserve is untouched. */
    *(.auditfixg_r2_room_text)
    *(.rodata.auditfixg_r2_room_in_text)
    /* Shared initial rule-file load and signed OBJT
       bounds refusal; original offkill/doom input sections retain their extents. */
    *(.auditfixg_r2_offrules_text)
    /* Owned heartbeat creation, bounded joins and
       the exit-owner adapter; no additional per-frame operations or strings. */
    *(.auditfixg_r2_heartbeat_text)
    /* regaudit F2: wakeable heartbeat waits and nonblocking fatal exit. */
    *(.auditfixg_f2_heartbeat_text)
    /* Newly reachable libctru timeout adapter (40 B, discarded in all four
       frozen R2 links). Keep its first live copy out of the frozen warm text. */
    *libctru.a:synchronization.o(.text.syncArbitrateAddressWithTimeout)
    /* pacer A + E1 (after auditfixg; UNDERTALE Old only, empty elsewhere): the audio threads' arena
       allocator (ctr_audio_system.c's end) and its log formats. Own names bypass every catch-all. Appended after
       the latest release input (AFTER_GOGUT), so every earlier Steam and GOG late address stays put. */
    *(.pacer_arena)
    *(.pacer_arena_ro)
    /* rngexact (after pacer E1; both games): native RNG mappings and builtin wrappers, including
       header helpers and constants. Appended after the latest release input (AFTER_GOGUT), so every earlier
       Steam and GOG late address stays put. */
    *z_rngexact*(.text .text.* .rodata .rodata.*)
    /* utsdread (UNDERTALE only, empty in DELTARUNE): the crash screen's SD card read
       title: argcrashSdOut, which notes whether the latest fatal line is an SD read, and argcrashPaintSd, which paints
       that title (z_argcrash.c's end), then its constants. Named outside .text.late.*. After GOG's block and dlgtop's
       lines (above GOG's block it would move GOG's late code and constants in GOG builds),
       so no earlier late address moves in any build. */
    *(.text_utsdread)
    *(.rodata.utsdread_in_text)
    /* utsdmem (UNDERTALE only, empty in DELTARUNE): the
       data.win check's buffer allocation, noted (ctr_data_version.c's CtrDataVersion_buffer), and the crash screen's
       paint call that shows its failure as out of memory (z_argcrash.c's argcrashPaintMem). */
    *(.text_utsdmem)
    /* auditfixg r1 port (after utsdmem; UNDERTALE only): cold reseed and isolated health/lives dispatch.
       Preserve all earlier owners, including the GOG block and dlgtop KEPT inputs. */
    *random.o(.text.late.auditfixg)
    *runner.o(.text.late.auditfixg)
    /* pacealign (UNDERTALE only, empty in DELTARUNE): a bench
       window's edges cut and log the pacer's numbers (z_pacealign.c, ctr_benchmark.c's and ctr_frame_pacer.c's
       ends), then its log lines. Named outside .text.late.* and .rodata.* so no catch-all takes them; appended, so no
       earlier late code moves. */
    *(.text_pacealign)
    *(.rodata.pacealign_in_text)
    /* The loading bar's gate and the fatal claim's guards (UNDERTALE
       only, all empty in DELTARUNE: source/ctr_r216_ut.h), appended so no earlier late code or constant
       moves: the loading bar's
       draw gate and the crash report's halt of it (z_loadscreen.c's end: lsDraw, psDraw, CtrLoadscreen_halt,
       CtrLoadscreen_drawing, lsSwapTop), the gate every crash-screen paint goes through and the painter's release
       when its thread parks for good (z_argcrash.c's end: argcrashPaintGated, argcrashLcdSkip, CtrArgcrash_labSleep),
       the fatal claim's clock (ctr_lab.c's end: CtrLab_fatalAt, and the claimants' way-in clock
       trampolines), the save guard (ctr_file_system.c's end: no save after a fatal claim, a deadline for those
       before it), and the Rosalina watcher's stop before a crash screen paints (ctr_rosalina.c's end:
       CtrRosalina_quiet, CtrRosalina_dark and CtrRosalina_threadPub, and z_argcrash.c's
       CtrArgcrash_quiet and CtrArgcrash_depart; CtrRosalina_watchRun, the watcher's thread, which
       lights the bottom after a crash stop). Named outside .text.late.* so the
       catch-alls leave them here. No constants (no late rodata). */
    *(.text_lshalt)
    *(.text_argcrashgate)
    *(.text_labfatal)
    *(.text_saveguard)
    *(.text_rosaquiet)
    /* leftcode (UNDERTALE Old only, empty elsewhere): the room's
       object code that the room load's first step left, read after the whole room load (z_roomload.c's end, reached
       through ctr_argui.c's call by a name CMakeLists.txt changes), then its log line. Named outside .text.late.*;
       appended (AFTER_GOGUT), so every earlier late symbol keeps its place. No statics of its own (rl's). */
    *(.text_leftcode)
    *(.rodata.leftcode_in_text)
    /* codeclose's wrap (UNDERTALE Old only, empty
       elsewhere): ccRoomCode, the body the wrap's kept place in .text.codeclose_late branches to (z_roomload.c's
       end). Appended (AFTER_GOGUT), so every earlier late symbol keeps its place. No constants or statics of its own. */
    *(.text_ccfix)
    /* dlgtop (after codeclose's .text_ccfix): cold console carry backup and bottom-only
       first-picture gate. */
    *(.text.dlgtopfix_late)
    /* Guarded cold carry bodies, appended after the player text. */
    *(.text.late.dlgtopguard)
    /* After dlgtop's .text.late.dlgtopguard: public UT's file-trigger refusal, appended
       after every earlier input. */
    *(.text_p51)
    *(.rodata.p51_in_text)
    /* utcredepi (after .rodata.p51_in_text; UNDERTALE Old only, empty elsewhere):
       __wrap_CtrTextures_roomLoadedOld, room-load promotion intent. Appended (AFTER_GOGUT). */
    *(.text_utcredepi)
    /* credroll (UNDERTALE, empty in DELTARUNE): the menu
       font painter's wrap that draws the Credits roll to the screen's top and bottom edges (z_credclip.c, reached
       through --wrap; the retired wrap keeps its slot above as credclipRetired_text). Named outside .text.late.*
       and outside z_credclip.o's catch-all; appended, so no earlier late code moves. */
    *(.text_credroll)
    /* dlglinger (UNDERTALE only): reject stale missing-draw dialogue replay. */
    *(.text.late.dlglinger)
    /* Shared fatal exit (after dlglinger): disable painting before graphics release; no state. */
    *(.text_fatalgfx)
    /* crispgap (after fatalgfx; UNDERTALE only, empty in DELTARUNE): Crisp text's even gaps (z_smalltext.c's
       end). Named outside .text.* so no catch-all takes it; appended, so no earlier late code moves. */
    *(.text_crispgap)
    /* smoothdef (after crispgap; UNDERTALE only, empty in DELTARUNE): settings.ini's Smoothing part lines
       as they were meant when saved (z_smalltext.c's stReadFileParts), and the help lines that say Recommended. */
    *(.text_smoothdef)
    *(.text_smoothdef_str)
    /* thinart edge (after smoothdef): UT battle-border coverage; outside .text.late.* so the
       earlier catch-all cannot move existing inputs. Inside edge: PC coverage for the star attack's
       backing outline. */
    *(.text.thinart_edge_late)
    *(.text.thinart_outline_late)
    /* bulletsplit (UNDERTALE Old writerfront builds only, empty elsewhere):
       the credits bullets' text drawn after their run (z_bulletsplit.c), its constants and that file's out-of-line
       copies of header functions. Named outside .text.late.* so no catch-all takes it; appended, so no earlier late
       code moves. */
    *(.text_bulletsplit)
    *(.rodata.bulletsplit_in_text)
    *z_bulletsplit.o(.text .text.* .rodata .rodata.*)
    /* saveaudit: native UT text/INI serialization and its out-of-line helpers. */
    *z_saveaudit_format.o(.text .text.*)
    /* R333: bounded foreign-entry skips and explicit startup error text. */
    *z_saveaudit_scan.o(.text .text.*)
    *(.text_saveauditfatal)
    *(.rodata_saveauditfatal)
    /* gomusic (UNDERTALE only, empty in DELTARUNE): copies of one
       song started in one step join sample-locked (ctr_audio_system.c's end), then their log line. Named outside
       .text.late.* and .rodata.* so no catch-all takes them; appended, so no earlier late code moves. */
    *(.text_gomusic)
    *(.rodata.gomusic_in_text)
    /* sfxshed (UNDERTALE Old only, empty elsewhere): a whole set's room
       load sheds cached sound effects for the set tiles the linear floor stopped (z_utstall.c's end,
       utshedFinish), then its log line. Named outside .text.* and .rodata.* so no catch-all takes
       them; appended, so no earlier late code moves. */
    *(.text_sfxshed)
    *(.rodata.sfxshed_in_text)
    /* audpar (UNDERTALE only): paused audio query membership. */
    *(.text.late.audpar)
    *(.text.late.audpar.offset)
    /* gounder (UNDERTALE Old only, empty elsewhere): copies of the song at unequal
       pitches share one decode (ctr_audio_system.c's end), then its log lines. Named as gomusic's, for the same reason. */
    *(.text_gounder)
    *(.rodata.gounder_in_text)
    /* sansspawn (after gounder; UNDERTALE Old only, empty elsewhere): draw_self_border_true's first call
       on an instance (z_sansspawn.c, and aot_table.c's aotuf_<k>). Named outside .text.late.*, so no catch-all takes
       it; appended, so no earlier late code moves. No constants, no statics. */
    *(.text_sansspawn)
    /* crisphud (after sansspawn; UNDERTALE only, empty in DELTARUNE): the battle HUD out of crispgap's even
       gaps (z_smalltext.c's end). Named outside .text.*, so no catch-all takes it; appended, so no earlier late code moves. */
    *(.text_crisphud)
    /* credwait (UNDERTALE only, empty in DELTARUNE): a moved Legal or Credits
       page waits for its screen's vblank before the copy (z_credclip.c's end, reached from ctr_legal.c's wrap). Named
       outside .text.* so z_credclip.o's catch-all leaves it here; appended, so no earlier late code moves. */
    *(.text_credwait)
    /* menupress (both games): a press in the options menu has its sound
       only if it changed something (ctr_optmenu.c's optKeysHeard, and the hooks at the end of ctr_legal.c and ctr_ctrlui.c).
       Named outside .text.*, so no catch-all takes it; appended, so no earlier late code moves. Its statics are
       .bss.menupress_late, below; its constants follow it. */
    *(.text_menupress)
    *(.rodata.menupress_in_text)
    KEEP(*(.rodata.noticekeep_in_text)) /* noticeKeep: no code refers to it */
    /* homeaudio (after menupress; UNDERTALE only, empty in DELTARUNE): the sound stops with the picture on HOME
       (z_argcrash.c's and ctr_audio_system.c's ends). Named outside .text.*, so no catch-all takes it; appended, so no
       earlier late code moves. No constants. With it libctru's aptShouldJumpToHome (its one caller is this code, so the
       link only now keeps it; in .text it would move every warm function after apt.o's by 56 B). */
    *(.text.aptShouldJumpToHome)
    *(.text_homeaudio)
    /* poffroom (after credwait; UNDERTALE Old only, empty elsewhere): the snow floor's Draw at rest
       (z_snowfloor.c, its wrapper and operands from aot_table.c) and draw_circle's fan as quads (ctr_renderer.c's end).
       Named outside .text.* so ctr_renderer.o's catch-all leaves it here; appended, so no earlier late code moves. */
    *(.text_snowfloor)
    *(.text_snowfloor_ops)
    *(.text_fanquads)
    /* dlgblank (UNDERTALE only, empty in DELTARUNE): a bottom transfer into
       the buffer on screen starts in the bottom's blank (ctr_gpu_queue.c's end). Named outside .text.* so its catch-all
       leaves it here; appended, so no earlier late code moves. */
    *(.text_dlgblank)
    /* menuhold (both games): held Up or Down on the options
       menu's lists, the ">" on the rows that open a page, and the FPS counter's corner over that menu (ctr_optmenu.c, and the
       two list ends in ctr_ctrlui.c and ctr_legal.c), then its constant. Named outside .text.*, so no catch-all takes it;
       appended, so no earlier late code moves. */
    *(.text_menuhold)
    *(.rodata.menuhold_in_text)
    /* keep-lit (UNDERTALE only, empty in DELTARUNE): the bottom
       backlight stays on with Other screen Off and dialogue there (z_keeplit.c). Appended, so no earlier late code moves.
       The first-update appends come after it. */
    *z_keeplit.o(.text .text.* .rodata .rodata.*)
    /* rosalow (UNDERTALE Old only, empty elsewhere): z_rosalow.c's
       code and constants, and ctr_rosalina.c's one function for it. Named outside .text.late.*, so the catch-alls leave
       it here; appended, so no earlier late code moves. */
    *(.text_rosalow)
    *z_rosalow.o(.text .text.* .rodata .rodata.*)
    /* First update (upd1), appended after every earlier line, so no earlier late code moves. */
    /* upd1-s7: fallible room-code arena, first after the lowering. */
    *(.text.late.upd1)
    /* parity: saved-room reinsertion order, after upd1-s7; no per-frame code or state. */
    *(.text.late.parity)
    /* drawbatch seam copy (after parity; UNDERTALE only, empty elsewhere): a fine draw whose texels span
       tiles draws from one copy of its tiles' parts (ctr_renderer.c's end) and its log formats. Named outside
       .text.late.* so ctr_renderer.o's catch-all leaves it here. */
    *(.drawbatch_text)
    *(.drawbatch_text_ro)
    /* oflog (UNDERTALE only, empty in DELTARUNE): a room
       change's open-files line skips the handle census where the kernel gives no count (z_oflog.c, through --wrap).
       Its code and its one string; appended, so no earlier late code moves. */
    *z_oflog.o(.text .text.* .rodata .rodata.*)
    /* entryload partial tiles (UNDERTALE Old only, empty elsewhere):
       the dialogue fonts' tiles kept packed in the heap (ctr_textures.c's end), then its constants. Named
       outside .text.*, so no catch-all takes it; appended, so no earlier late code moves. */
    *(.text_entryload)
    *(.rodata.entryload_in_text)
    /* thinrule (after entryload and every earlier late line; UNDERTALE
       only, empty in DELTARUNE): Smart smoothing's whole-rows table (z_thinrule.c) and the fallback that draws from
       it (ctr_renderer.c; emitPageRegionVisible stays in place, only its call to smartEmitAveraged now goes to
       thinruleAveraged), then its constants. Named outside .text.* and .rodata.*, so no catch-all takes them;
       appended, so no earlier late code moves. */
    *(.text_thinrule)
    *(.rodata.thinrule_in_text)
    /* stackfloor (UNDERTALE only, empty in DELTARUNE):
       no thread stack under 8 KiB; ctr_memory.c's threadCreate wrap calls
       it (z_stackfloor.c). Appended, so no earlier late code moves. */
    *z_stackfloor.o(.text .text.* .rodata .rodata.*)
    /* menufirst (UNDERTALE only, empty in DELTARUNE): the options menu's
       sounds cached at each room load and its page copied at its screen's vblank (ctr_optmenu.c's end). Named outside
       .text.*, so no catch-all takes it; appended, so no earlier late code moves. No constants, no statics. */
    *(.text_menufirst)
    /* scanout (UNDERTALE only, empty in DELTARUNE):
       a setup notice's page painted in its screen's spare buffer and copied
       at that screen's vblank (z_scanout.c). Named outside .text.*, so no catch-all takes it; appended, so no earlier
       late code moves. No constants, no statics. */
    *(.text_scanout)
    /* packopen:
       startup-only loader handle warming (ctr_audio_system.c's end); no data or bss. The catch-all
       excludes ctr_audio_system.o, so this line places it; appended, so no earlier late code moves. */
    *(.text.late.packopen)
    /* loadclass (UNDERTALE only, empty in DELTARUNE): the opener's note
       link that opens the intro story's song at boot and asks the phase-song spare for the title's noise
       and the cast roll's first song (ctr_audio_system.c's end). The catch-all excludes ctr_audio_system.o, so
       this line places it; appended, so no earlier late code moves. No constants, no statics. */
    *(.text.late.loadclass)
    /* musicloop (UNDERTALE only,
       empty in DELTARUNE): a stopped stream's PC fade and the both-channel loop seam (ctr_audio_system.c's end).
       Named outside .text.*, so no catch-all takes it; appended, so no earlier late code moves. No constants, no
       statics. */
    *(.text_musicloop)
    /* errtext (UNDERTALE only, empty
       in DELTARUNE): expanded button names and game-font sprites (z_errtext_e1.c), its constants and
       ctr_renderer.c's two words for it. No file wildcard above matches z_errtext_e1.o; appended, so no
       earlier late code moves. */
    *(.text.errtext_e1)
    *(.rodata.errtext_e1_in_text)
    *z_errtext_e1.o(.text .text.* .rodata .rodata.*)
    /* menuborder (UNDERTALE
       only, empty in DELTARUNE): the menu frame's third ring, drawn on the spare page just before its copy
       (z_menuborder.c). Named outside .text.*, so no catch-all takes it; appended, so no earlier late code moves. */
    *(.text_menuborder)
    /* bonepulse: bone objects'
       sprite parts and rectangles moved as one piece on a halved target (ctr_renderer.c's end), then its constants
       (the three object names). Named outside .text.* and .rodata.*, so no catch-all takes them; appended, so no
       earlier late code moves. */
    *(.text_bonepulse)
    *(.rodata.bonepulse_in_text)
    /* snowkick (UNDERTALE Old
       only, empty elsewhere): the snow floor's Draw with kicked balls (z_snowkick.c), then gmlaot's wrapper for it
       and its operands (aot_table.c, UTF_NATIVE_NEXT). Named outside .text.*, so no catch-all takes them; appended,
       so no earlier late code moves. No statics; its constants are in its code. */
    *(.text_snowkick)
    *(.text_snowkick_ops)
    /* thinslot (UNDERTALE only, empty in
       DELTARUNE): the bubble art after any number of Smart copies and on GOG, as links wrapped around thinart's
       unchanged ones (z_thinart.c's end), then its one constant. Named outside .text.* and .rodata.*, so no catch-all
       takes them; appended, so no earlier late code moves. Its one flag is in the padding of thinart's statics. */
    *(.text_thinslot)
    *(.rodata.thinslot_in_text)
    /* noticescroll (after thinslot): the Legal/Credits bulk
       clear, with its r1-preserving ABI bridge. No state. ctr_legal.o is excluded from the catch-all; appended, so
       every existing symbol keeps its address. */
    *(.text.late.noticescroll)
    /* menuquiet: the options menu's silent
       back/close classification (ctr_optmenu.c). Appended, so no earlier late code
       moves. */
    *(.text_menuquiet)
    /* gmlstubs: legacy
       background variables, code and constants both in appended late text, then its bridge. Appended, so no
       earlier late code moves. */
    *z_gmlstubs.o(.text .text.* .rodata .rodata.*)
    *(.gmlstubs_bridge)
    /* papvoice (UNDERTALE only,
       empty in DELTARUNE): the sound plan's small text voices read at their play (z_utsfx.c's and
       ctr_audio_system.c's ends). Named outside .text.*, so no catch-all takes it; appended, so no earlier late
       code moves. No constants, no statics. */
    *(.text_papvoice)
    /* popbot (UNDERTALE only,
       empty in DELTARUNE): overworld popups on
       the bottom screen with the dialogue (z_popbot.c), its constants and ctr_renderer.c's layout words for it. No
       file wildcard above matches z_popbot.o; named outside .text.*, appended, so no earlier late code moves. */
    *(.text_popbot)
    *(.rodata.popbot_in_text)
    *z_popbot.o(.text .text.* .rodata .rodata.*)
    /* quitblack (after popbot; UNDERTALE): the two-screen Quit
       present and menu adapters. Outside .text.late.* so the optmenu/renderer catch-alls above cannot consume the
       new tail. No state. */
    *(.text_quitblack)
    /* essayend (UNDERTALE only): applet return and the hold/alarm finish; original swkbd entries retain their slots. */
    *(.text.late.essayend)
    /* btmoving (UNDERTALE Old
       only, empty elsewhere): btlentry's check that the soul is still flying to its battle spot (z_btlentry.c's
       btMoving) and its choice of what to read ahead (btTarget: a New Home story battle reads its room's own set),
       then their names. Outside btlentry's fixed slot; named outside .text.*, so no catch-all takes it; appended,
       so no earlier late code moves. Its state lives in btlentry's bt (taken from the code path's buffer): no bss
       is added. */
    *(.text.btmoving_late)
    *(.rodata.btmoving_in_text)
    /* errtext centering (in S8b after btmoving, as the last late input; never beside the old line):
       the long-button cell's centering geometry. No earlier slot grows. */
    *(.errtext_center_late)
    /* dlgwhite (after errtext centering):
       keep fills in recorded dialogue. */
    *(.text_dlgwhite)
    /* numcache (after dlgwhite; both games): the size a thread's number-cache walk
       takes and, on UNDERTALE Old 3DS, the audio arena's calloc zeroing its whole block (z_numcache.c). Named
       outside .text.late.* so no catch-all takes them; appended, so no earlier late code moves. No constants, no
       statics. */
    *(.text_numcache)
    /* dwkeep (after numcache; UNDERTALE only, empty in DELTARUNE): data.win's later
       opens to read as sub-files of one kept handle (z_dwkeep.c), then its constants, kept in late text. Named
       outside .text.late.* and .rodata.late.* so no catch-all takes them; appended, so no earlier late code moves. */
    *(.text_dwkeep)
    *(.rodata.dwkeep_in_text)
    /* closehand (after dwkeep; UNDERTALE Old only, empty elsewhere): the room
       change's texture file closes handed to the tile reader (ctr_textures.c's and ctr_tile_reader.c's ends). Named
       outside .text.late.*; appended, so no earlier late code moves. No constants, no statics. */
    *(.text_closehand)
    /* popbot2 (after closehand; UNDERTALE only, empty in DELTARUNE): the
       popups' later logic (z_popbot2.c; z_popbot.c's wrappers call into it), its constants and
       ctr_renderer.c's two later layout words. Named outside .text.*, so no catch-all takes them; appended, so no
       earlier late code moves. */
    *(.text_popbot2)
    *(.rodata.popbot2_in_text)
    *z_popbot2.o(.text .text.* .rodata .rodata.*)
    /* battlesplit (after popbot2; UNDERTALE only, empty in DELTARUNE): the split battle layout,
       ctr_renderer.c's layer and present and z_battlesplit.c's routing, settings and their constants. Named outside
       .text.*, and no file wildcard above matches z_battlesplit.o; appended, so no earlier late code moves. */
    *(.text_battlesplit)
    *z_battlesplit.o(.text .text.* .rodata .rodata.*)
    /* battletouch (after menuborder; UNDERTALE only, empty in DELTARUNE): the stylus in
       battles (z_battletouch.c), its constants, and libctru's hidTouchRead, first linked by it (CMakeLists.txt drops that
       line for DELTARUNE, whose Old pin keeps it in the library tail). Named outside .text.late.* and no file wildcard
       above matches z_battletouch.o; appended, so no earlier late code moves. */
    __h1battletouch_sec_start = ABSOLUTE(ALIGN(8));
    *(.text.battletouch_late)
    /* codediet B: the Battles page code never wrapped in (bmPageDraw, bmPageKeys, the three CtrCtrlui wraps) and the
       CtrInput_take wrap's pad to its old size (3,432 B, the section's end) left the link: an H1 hole that pads the
       section back to its old size, H1BATTLETOUCH_TEXT_SIZE (9,080 B, UNDERTALE; 0 elsewhere), counted from its own
       start (ALIGN(8), the input's own alignment, read without moving the location counter: DELTARUNE New's is 4 mod 8
       here, and this input is empty there). It sits after GOG's block, where GOG builds put
       it G bytes later than Steam builds, so it can't end on a fixed address (test_gogut_late_order): relative to the
       section's start, it puts its constants and everything after it back in Steam and GOG builds alike. A section
       already longer (a test profile) pads nothing; release builds ASSERT it is not (H1BATTLETOUCH_TEXT_CAP). */
    *(.text.h1hole.battletouch)
    __h1battletouch_text_gap_start = ABSOLUTE(.);
    . += (__h1battletouch_text_gap_start > __h1battletouch_sec_start && __h1battletouch_text_gap_start <= __h1battletouch_sec_start + /* H1BATTLETOUCH_TEXT_SIZE */ 0) ? (__h1battletouch_sec_start + /* H1BATTLETOUCH_TEXT_SIZE */ 0 - __h1battletouch_text_gap_start) : 0;
    __h1battletouch_text_gap_end = ABSOLUTE(.);
    *(.rodata.battletouch_in_text)
    *z_battletouch.o(.text .text.* .rodata .rodata.*)
    *libctru.a:hid.o(.text.hidTouchRead)
    /* crispread (after battletouch;
       UNDERTALE only, empty in DELTARUNE): Mettaton EX's letters kept apart (z_smalltext.c's end: stCarry's
       and bcMake's even-gap calls go here first), then its one constant. Named outside .text.* and .rodata.*, so
       no catch-all takes them; appended, so no earlier late code moves. No statics. */
    *(.text_crispread)
    *(.rodata_crispread)
    /* menutime (after btmoving; UNDERTALE only, empty in
       DELTARUNE): the options menu's open and close timed for the log, its glyphs read at a room load and the
       closing press's redraw skipped (z_menutime.c), ctr_optmenu.c's CtrOptmenu_pressResumes, then their
       constants. Named outside .text.* and .rodata.*, so no catch-all takes them; appended, so no earlier late code
       moves. */
    *(.text_menutime)
    *(.text_menutime_opt)
    *(.rodata.menutime_in_text)
    /* logfix (after menutime; both games): z_logfix.c's
       vsnprintf for ctr_audio_system.c (a cut text keeps its newline and says so) and the sound-effect pack's post that
       splits a long record, then their constants. Named outside .text.* and .rodata.*, so no catch-all takes them;
       appended, so no earlier late code moves. No data. */
    *(.text_logfix)
    *(.rodata.logfix_in_text)
    /* heldslow (UNDERTALE only, empty in DELTARUNE): ctr_frame_pacer.c's
       appended record keeping, then z_heldslow.c's printer and its constants. */
    *(.text_heldslow)
    *(.text_heldslow_print)
    *(.rodata.heldslow_in_text)
    /* heldslow's bottom count (UNDERTALE only): ctr_gpu_queue.c's appended code around dlgblank's answer. */
    *(.text_heldslow_blank)
    /* fightpix (after heldslow; UT only): cold meter-alpha packing and image-fallback hooks. */
    *(.text.fightpix_late)
    /* labguard (UNDERTALE non-public builds only, empty in every public build): the lab's
       startup guard and bounded leave (z_labguard.c), its code and constants. Appended, so every existing symbol keeps
       its address. */
    *z_labguard.o(.text .text.* .rodata .rodata.*)
    /* loadclass (after closehand; UNDERTALE only, empty in DELTARUNE): two layers of one
       song join sample-locked (ctr_audio_system.c's end). Named outside .text.late.* so no catch-all takes it;
       appended, so no earlier late code moves. No constants, no statics. */
    *(.text_lcpair)
    /* loadclass (UNDERTALE only, empty in DELTARUNE): the DSP-miss log
       line and the later sounds opened ahead (ctr_audio_system.c's end), then its template, kept in late text.
       Named outside .text.late.* and .rodata.late.* so no catch-all takes them; appended, so no earlier late
       code moves. */
    *(.text_lclater)
    *(.rodata.lclater_in_text)
    *(.text.late.dimlight)
    /* dimlight: its newly linked SDK calibration reader (76 B) must also stay out of ordinary text. */
    *libctru.a:cfgu.o(.text.CFG_GetConfigInfoBlk8)
    /* dimlight startup-hang correction: newly linked public LCD getter, cold and appended. */
    *libctru.a:gsplcd.o(.text.gspLcdGetSessionHandle)
    /* dimlight: public SRV session getter for zero-wait LCD acquisition. */
    *libctru.a:srv.o(.text.srvGetSessionHandle)
    /* dimlight: append its read-only formats here, as screens/argui do above.
       New Steam has only 245 B in late rodata; these formats need 285 B. */
    *(.rodata.late.dimlight)
    /* handover: after noon inputs; lab arming and main's completed stall-tap delivery. */
    *(.text.late.handover)
    *(.text.late.handover.h1)
    /* asgorelong (after dlgwhite; UNDERTALE only,
       empty in DELTARUNE): the fine sprite path with an ember's tile switch planned (ctr_renderer.c's end), copied
       from utasgore's functions, which keep their place. Named outside .text.*, so no catch-all takes it; appended,
       so no earlier late code moves. No constants, no statics. */
    *(.text_asgorelong)
    /* asgorelong T1 (after asgorelong's line; UNDERTALE only): the bubble clip's plan lookup and what decides a plan is
       still good (z_smalltext.c's bcPlanFor). Named outside .text.*, so no catch-all takes it; appended, so no earlier
       late code moves. */
    *(.text_asgorelong_bc)
    /* firstboot (after fightpix; UNDERTALE only, empty
       in DELTARUNE): the first time setup's moving bar (z_loadscreen.c's CtrFirstboot_packRun, its fill math inlined
       from ctr_firstboot_fill.h) and the worker's done and claimed work it reads (ctr_texture_pack.c's
       CtrPackWorker_firstbootWork, at that file's end). Named outside .text.*, so no catch-all takes it; appended, so
       no earlier late code moves. No constants outside the text, no statics. */
    *(.text_firstboot)
    /* hplcopy (after musicloop; UNDERTALE Old only,
       empty elsewhere): a short looping stream
       played fast reads a copy decoded on the app core (ctr_audio_system.c's end), then its log lines. Named outside
       .text.*, so no catch-all takes it; appended, so no earlier late code moves. */
    *(.text_hplcopy)
    *(.rodata.hplcopy_in_text)
    /* hitcheck: collision-only PC float bbox and pair test. */
    KEEP(*(.text.late.hitcheck))
    *z_hitcheck.o(.text .text.* .rodata .rodata.*)
    /* battletouch, appended (UNDERTALE only, empty in DELTARUNE): everything z_battletouch.c
       added after its first slot above: the SOUL kinds after red, their names and the merge's body (the
       slot's CtrInput_take wrap branches here, padded to its old size). Named outside .text.* and .rodata.*, so the
       z_battletouch.o line above does not take them; appended, so the slot and everything after it keep their
       addresses. New battletouch code goes to the third pair at the end of late text. */
    *(.text_battletouch2)
    *(.rodata_battletouch2)
    /* drawbirth: admission helper, after battletouch2 and every earlier
       text symbol. */
    *(.text.late.drawbirth)
    /* seamlocal (after hplcopy; UNDERTALE, empty elsewhere): the local loop-seam
       rule's read layer, cached-loop fix and registration (ctr_audio_system.c's end). */
    *(.text_seamlocal)
    /* tilenames (after btmoving; UNDERTALE Old only, empty elsewhere): a log
       line for each tile a draw reads from the SD card in play (z_utstall.c's end, CtrTilenames_*; entryload's wraps
       call it), then its log formats. Named outside .text.late.* and .rodata.late.*, so no catch-all takes them;
       appended, so no earlier late code moves. */
    *(.text.tilenames_late)
    *(.rodata.tilenames_in_text)
    /* bthand (after tilenames; UNDERTALE Old only, empty elsewhere): btlentry's
       finished reads handed to the battle room's load (z_btlentry.c's end, CtrBtHand_roomLoad; ctr_textures.c's room
       load call goes to it, then to utfade A's), then its log format. Appended, so no earlier late code moves; its
       state is btlentry's bt and utfade A's ua: no bss is added. */
    *(.text.bthand_late)
    *(.rodata.bthand_in_text)
    /* battlesplit placement (UNDERTALE only, empty in DELTARUNE):
       CtrRenderer_bsPresent5, the seam table and its readers (ctr_renderer.c's and z_battlesplit.c's
       .text_battlesplit5 and .rodata_battlesplit5). Appended, so nothing before it moves. */
    *(.text_battlesplit5)
    *(.rodata_battlesplit5)
    /* crispread2 (per line, after battlesplit5;
       UNDERTALE only, empty in DELTARUNE): a line of Mettaton EX's keeps 1 px letter gaps when the whole line fits its
       bubble (z_smalltext.c's end: stCarry's and bcPlanFor's calls go here first). Named outside .text.*, so no
       catch-all takes it; appended, so no earlier late code moves. No constants; its state is .bss_crispread2. */
    *(.text_crispread2)
    /* battlesplit menu-pick log (UNDERTALE only, empty in DELTARUNE): the log line
       that times the bottom after a FIGHT/ACT/ITEM/MERCY pick: its constants (z_battlesplit.c's .rodata_battlesplit6),
       then its code (.text_battlesplit6). Appended after crispread2, so nothing before it moves. */
    *(.rodata_battlesplit6)
    *(.text_battlesplit6)
    /* battletouch, third pair (after battlesplit6;
       UNDERTALE only, empty in DELTARUNE): battletouch code added after its second pair:
       the options rows on the main page and the pen log (z_battletouch.c's .text_battletouch3 and
       .rodata_battletouch3). Named outside .text.* and .rodata.*; appended, so nothing before it moves. */
    *(.text_battletouch3)
    *(.rodata_battletouch3)
    /* battlesplit, pick log fixes (UNDERTALE only, empty in DELTARUNE): the
       split end that also gives up the dialogue row (ctr_renderer.c's CtrRenderer_bsLeave8), and the pick log
       with its screen sampler in test builds only (z_battlesplit.c's .text_battlesplit8; its constants,
       .rodata_battlesplit8, went with the legacy Split renderer), in place of the pick log's second
       version (battlesplit7, now gone). Appended, so nothing before it moves. */
    *(.text_battlesplit8)
    /* layout (after battlesplit8; UNDERTALE only, empty in DELTARUNE): the element layout
       model, its settings links and the stylus's bottom-screen answer (z_layout.c), its constants and ctr_renderer.c's
       two words for it. Named outside .text.* and .rodata.*; no file wildcard above matches z_layout.o; appended, so no
       earlier late code moves. */
    *(.text_layout)
    *(.rodata_layout_in_text)
    *z_layout.o(.text .text.* .rodata .rodata.*)
    /* bonegate: appended after layout; UT release, diagnostics excluded. */
    *(.text_bonegate)
    *(.rodata.bonegate_in_text)
    /* battlesplit, Muffet (UNDERTALE only, empty in DELTARUNE): her encounter
       table (bsTables9, gone with the compiled tables) and the capture hook that reads
       the arena layer for sprite_create_from_surface of the application surface on a split frame (z_battlesplit.c's
       .rodata_battlesplit9, then .text_battlesplit9 from z_battlesplit.c and ctr_renderer.c). Appended after
       bonegate, so nothing before it moves. */
    *(.rodata_battlesplit9)
    *(.text_battlesplit9)
    /* paintchg: cache composition, appended after every existing late input. */
    *(.text.late.paintchg)
    *z_boxcache.o(.text .text.* .rodata .rodata.*)
    /* First referenced by paintchg; keep the new libctru entry out of warm text. */
    *libctru.a:synchronization.o(.text.RecursiveLock_TryLock)
    /* Idle painter contract: a new append, never growth of an earlier block. */
    *(.text.late.paintchg_idle)
    *z_bottompaint.o(.text .text.* .rodata .rodata.*)
    /* paintchg provider LCD scope fix; the whole provider tail after battlesplit9. */
    *(.paintchg_lcdscope_code)
    *(.paintchg_lcdscope_const)
    /* asrsplit (UNDERTALE Old and New): guarded fine-sprite command-room slow path;
       appended after paintchg's tail, no constants or mutable state. ctr_renderer.o is excluded
       from the catch-all. */
    *(.text.late.asrsplit)
    /* battletouch, fourth pair (UNDERTALE only, empty in DELTARUNE): the menus, the pen's scope and the tap on typing
       text (z_battletouch.c's .text_battletouch4 and .rodata_battletouch4), with the menus' look and runner.c's
       default-draw forwarder (drawSelfLook) in .text_battletouchfill. */
    *(.text_battletouch4)
    *(.text_battletouchfill)
    *(.rodata_battletouch4)
    /* layout, appended pair (after battletouch's fourth pair;
       UNDERTALE only, empty in DELTARUNE): code changed or added after .text_layout, kept apart so .text_layout and
       everything after it keep their addresses: the guard and yield (lyGuardMove8, CtrLayout_yield8; lyStage's call
       and ctr_renderer.c's yield hook name them, the old two stay unused), the keep-lit question and the scene
       table's loader (z_layout.c's .text_layout2 and .rodata_layout2_in_text). Named outside .text.* and .rodata.*,
       so the z_layout.o line above takes neither. */
    *(.text_layout2)
    *(.rodata_layout2_in_text)
    /* battlesplit on the scene table (after layout's appended pair; UNDERTALE only, empty in
       DELTARUNE): the admissions, places and encounter classes from layout's scene table; no table, every battle
       Original (z_battlesplit.c's .text_bsscene). The four calls were pointed here; appended, so nothing before it
       moves. */
    *(.text_bsscene)
    /* battlesplit, a room's own split scene (the first Flowey's tutorial fight; UNDERTALE only, empty
       in DELTARUNE): the room let in as a battle room with its own group, its place and classes from its scene in
       the scene table (z_battlesplit.c's .text_battlesplit10). Appended after the scene table's, so nothing before
       it moves. */
    *(.text_battlesplit10)
    /* battlesplit, the lift's guard (UNDERTALE only, empty in DELTARUNE): the guard that no longer
       moves the bottom, and the placement switch's key off (z_battlesplit.c's .rodata_battlesplit11, then
       .text_battlesplit11). Napstablook's tears and the fights with no lift are scene table rows. Appended after the
       room scene's. */
    *(.rodata_battlesplit11)
    *(.text_battlesplit11)
    /* battlesplit, the router and the runs (UNDERTALE only, empty in DELTARUNE): a draw across
       the band and the guard's own draw on both screens, and each later draw of a plain or turned run routed as
       the full way would route it (z_battlesplit.c's and ctr_renderer.c's .text_battlesplit11f). Appended after
       the guard's. */
    *(.text_battlesplit11f)
    /* battlesplit13 (UNDERTALE only, empty in DELTARUNE): CtrRenderer_bsBegun13, the split's bottom
       target made again when the screen set-up inside beginFrame dropped it, and its log line (ctr_renderer.c's
       .rodata_battlesplit13, then .text_battlesplit13). Appended after the router's. */
    *(.rodata_battlesplit13)
    *(.text_battlesplit13)
    /* homesave (UT only): lifecycle drain and early watchdog pause; no new mutable state.
       Names bypass the old generic .text.late.* and z_sleepflush.o(.text.* .rodata.*) catch-alls. */
    *(.homesave_code .homesave_const)
    /* bottomflip (after battletouch's fourth pair; UNDERTALE only, empty in
       DELTARUNE): a held bottom flip presented from the bottom's own vblank, and both screens' real shown counts
       (the end of ctr_frame_pacer.c), code and its log line. Named outside .text.late.* and .rodata.late.* so no
       catch-all takes them. */
    *(.text.bottomflip_late)
    *(.rodata.bottomflip_in_text)
    /* movehold (after bottomflip; UNDERTALE only, empty in DELTARUNE): the
       game picture a screen move kept up, counted as its frame's (the end of ctr_frame_pacer.c). Code only; its
       state is in heldslow's heap state. Named outside .text.late.* so no catch-all takes it. */
    *(.text.movehold_late)
    /* reclaim (after movehold; UNDERTALE only, empty in DELTARUNE): main.c's
       reclaimBottomForConsoles makes only the consoles' screen single buffered, not the game's after a move to the
       bottom (the end of ctr_gpu_queue.c). Code only. Named outside .text.late.* so no catch-all takes it. */
    *(.text.reclaim_late)
    /* hitcheck readers (after reclaim): outside .text.* so colline's earlier object
       catch-all cannot consume it. */
    KEEP(*(.text_hitcheck_readers_late))
    /* lcstop (after hitcheck; UNDERTALE only, empty
       in DELTARUNE): the asset query's short window after a stop, and the stop entries that note it
       (ctr_audio_system.c's end); the pointers keep sndcutStopSound and ctrStopAll, which the vtable no longer
       names. Appended, so nothing before it moves. */
    *(.text_lcstop)
    KEEP(*(.rodata_lcstop_in_text))
    /* noticescroll follow-up: resident records and bounded FILE fallback; preserve the composed clear slot. */
    *(.text.late.noticescroll_cache)
    /* Port menu copies retain their presentation slot; no shared renderer change or extra wait. */
    *(.text.late.noticescroll_menucopy)
    *(.text.late.benchsettings .rodata.benchsettings_in_text)
    /* shopsplit: completed-frame crops, appended after composed dv8q. */
    *(.text.late.shopsplit)
    *(.rodata.late.shopsplit)
    /* battletouch, fifth pair (UNDERTALE only, empty in DELTARUNE): the pad, the cursor put-back
       and the menu leave (z_battletouch.c's .text_battletouch5 and .rodata_battletouch5). */
    *(.text_battletouch5)
    *(.rodata_battletouch5)
    /* gpuburst F1 (UNDERTALE Old): CtrMemory_vramAllocTop by VRAM bank (z_vramtop.c), appended after dv8s. */
    *(.text.late.gpuburst)
    /* bootline: UT console-only startup swap; appended after gpuburst's line (compose order, dv8u). */
    *(.text.bootline_console_late)
    /* letterdraw (UNDERTALE Old only, empty elsewhere): writerfront's once-per-data.win check
       (z_writerfront.c's wfCheck), moved here so writerfront's slot keeps its size with the record-then-draw code in
       it. Named outside .text.* so z_writerfront.o's line above leaves it here. */
    *(.text_letterdraw_late)
    /* battletouch's pen-log context (CTRPORT_PEN_LOG, dev and touch-test builds only, empty in every
       release build): z_battletouch.c's btPenNote and its helpers; later appends
       follow it. Test builds' late addresses already differ from release (dev-only code sits earlier too). */
    *(.text_battletouchpen)
    *(.rodata_battletouchpen)
    /* battlesplit (UNDERTALE only, empty in DELTARUNE): the bottom backlight through a split
       frame's set-up (z_battlesplitbsr.c, ctr_renderer.c's CtrRenderer_bsLitBsr), appended after letterdraw's
       appends, so nothing before it moves; then its development-only part (z_dimlight.c's backlight log and
       z_battlesplitbsr.c's failed-open log; empty in every release build). Named outside .text.late.* and
       .bss.late.*, so the catch-alls above leave them here. */
    *(.text_bsr)
    *(.text_bsrdev)
    *(.rodata_bsrdev_in_text)
    /* layoutd (the held top target's lend; UNDERTALE only, empty in DELTARUNE): its
       code and constants in z_layout.c and z_battlesplit.c. After the battlesplit sections, before the repack
       test pair, so no earlier late address moves; nothing pins an address here. Named outside .text.*
       and .rodata.* (as battletouch's fifth pair): z_layout.o and z_battlesplit.o have object catch-alls above. */
    *(.text_layoutd)
    *(.rodata_layoutd)
    /* battletouch's stylus hint (UNDERTALE only, empty in DELTARUNE): its session state and paint. */
    *(.text_battletouchhint)
    *(.rodata_battletouchhint)
    /* asrhold bench-ready ready-clear (after the hint pair): 176 B per model. */
    *(.text_asrholdbenchready)
    /* touchui: shared sample reader, synthetic keys,
       registered sound wrapper and late constants. State remains on the heap. */
    *(.touchui_text)
    *(.touchui_ro)
    *z_touchui.o(.text .text.* .rodata .rodata.*)
    *ctr_renderer.o(.text.CtrRenderer_getDisplay)
    /* Cold naming code/constants leave AAC; after shopsplit and our existing append. */
    *(.touchname_text)
    *(.touchname_ro)
    /* touchui queue packages only: append after the existing touchui code and constants. */
    *(.touchqueue_text)
    *(.touchqueue_ro)
    /* gpuburst (UNDERTALE): the draw alpha byte's stubs and their table (ctr_renderer.c's end), appended
       after asrhold's bench-ready section and touchui's block, before the repack test pair, so no earlier late
       address moves. */
    *(.text.late.alphabyte)
    *(.rodata.late.alphabyte)
    *(.text_dlgflash)
    *(.rodata.dlgflash_in_text)
    /* S4: infrequent loan acquire/return and room-change arbitration. */
    *(.text.late.dlgtop4)
    /* mexdlg native-M adapter: appended ordinary late text, no fixed address. */
    *(.text_mexdlg .rodata_mexdlg)
    *(.text_screenmovestamp)
    *(.rodata_screenmovestamp)
    *(.text_menulag)
    /* Shops and SAVE: whole-game-bottom input only; no AAC or static state. */
    *(.text_touchshops)
    *(.rodata_touchshops)
    /* fpsghost: accepted menu actions retire a deselected top-margin counter. */
    *(.text.late.fpsghost)
    *(.text_fpsghost_return)
    /* letterdraw D4 on dv8u19: ordinary late input after fpsghost (sfxlate follows; composed in that order). */
    *(.text_letterdraw4_late)
    /* sfxlate: room-258 fan preparation; repack test inputs remain last. */
    *(.text_sfxlate)
    /* letterdraw glyph-pair memo (after sfxlate; UNDERTALE Old only, empty elsewhere): z_smalltext.c's
       stCarry memo (its file end). Named outside .text.*, so z_smalltext.o's object line leaves it here; appended,
       so nothing before it moves. */
    *(.text_letterdraw_memo)
    /* letterdraw plan variants (after the memo; UNDERTALE Old only, empty elsewhere): z_smalltext.c's
       bcPlanFor body and its variant block (its file end). Named outside .text.*, so z_smalltext.o's object line leaves
       it here; appended, so nothing before it moves. */
    *(.text_letterdraw_plan)
    /* Enemy speech tap key: append only, after all composed ordinary late tenants. */
    *(.text_battletouchbubble)
    /* battlesplit22: the Split's top margin (what reaches above the view, drawn above the band); UNDERTALE only. */
    *(.text_bsmargin22 .rodata_bsmargin22)
    /* battlesplit W1: the SOUL's entry travels to its split place (z_battlesplit.c's end); UNDERTALE only. */
    *(.text_bsentry .rodata_bsentry)
    /* battlesplit box-follow lift: the Royal Guards' and Pyrope's lift follows the box (z_battlesplit.c's end); UNDERTALE only. */
    *(.text_bsfollow .rodata_bsfollow)
    /* stalecarry (UNDERTALE development builds only, empty in every release build): the
       screen-move probe at ctr_frame_pacer.c's end, code and constants. */
    *(.text_stalecarry .rodata_stalecarry)
    /* parity collision: append after every frozen-stage late input. */
    *(.text.late.parity_collision)
    *(.text.late.parity_collision_membership)
    /* battletouchtap: the view call first (btViewT: speech X+Z while typing, a text tap held into a
       defence follows, the game-over Z); append only. */
    *(.text_battletouchtap .rodata_battletouchtap)
    /* exitfiles tail (all builds): the exit files guard's prepare mark and
       its progress read (ctr_exit_files.c's filesPrepare and filesProgress). Appended after every fixed hole and
       after parity's and battletouchtap's appends, so .text.late.exithang.files keeps its size and nothing before
       this moves. */
    *(.text_exitfiles_late)
    /* bootbar (UNDERTALE only, empty in DELTARUNE): the first time
       setup's bar goes on from the load's (z_loadscreen.c's bb* functions and its data.win version chain link).
       After the exitfiles tail; appended, so no earlier late code moves. */
    *(.text_bootbar_late)
    /* repack test install (build.sh repacktest= test builds only, empty in every release build):
       diag/ctr_repack_test.c's code and constants, last, so adding them moves no other late address of that test
       build (its late addresses still differ from release). Keep these last; new appends go above this comment. */
    *(.text_sfxboost)
    /* Game-over N: append after every dev-line shipping input. */
    *(.text_gameoverscreen .rodata_gameoverscreen)
    /* battletouch: the menus' look (no menu SOUL after a touch, all orange after a re-tap) and ITEM's
       edges; the view call, the take wrap and the swap's second names; append only. */
    *(.text_battletouchmenu .rodata_battletouchmenu)
    /* Dialogue return: append after every existing production tenant. */
    *(.text_dlgretire_late)
    *(.text_fpsghost_hintpage)
    /* Adopt the ordinary close's black transfer before returning to play. */
    *(.text_dlgcloseblack_late)
    /* Screenshot notice under the options menu (hiscase, bug-notice-stale-optrow): append only. */
    *(.text_noticegate_late)
    /* gofps: the move up's page copy without the counter (z_gofps.c); appended. */
    *(.text_gofps_late)
    /* utkDrawSprite and game over's sprite entries as one call (ctr_gameoverscreen.inc's
       CtrGameover_fuseSprite, installed in abqTargets slot 25 by utwindow_compile.py); append only. UNDERTALE New
       only: on Old, UT_COLD_TEXT puts it in the AAC text slot (.aacout.text.asgfuse, aacout.cmake). */
    *(.text_asgfuse)
    /* bschoice: a room with its own split scene that bsTouchRooms
       doesn't name (Flowey's ending) is a battle's first room for the move up (z_battlesplit.c's bsTouchRoomCh;
       UNDERTALE only); append only. */
    *(.text_bschoice)
    /* soulfly: the entry flight across the seam on an unlifted bottom (z_battlesplit.c's
       CtrBattlesplit_entrySF, called by layout's chain18); UNDERTALE New only: on Old, UT_COLD_TEXT puts it in
       the AAC text slot (.aacout.text.soulfly, aacout.cmake); empty in DELTARUNE; append only. */
    *(.text_soulfly)
    /* samestart (UNDERTALE; ctr_samestart.inc): the second of two same-step plays starts on the first's
       DSP frame; append only. UNDERTALE New only: on Old, UT_COLD_TEXT puts it in the AAC text slot
       (.aacout.text.samestart, aacout.cmake). */
    *(.text_samestart)
    /* btchoice (drag then tap on the two-button choice screens; z_battletouch.c's
       btChHeart, btReadCh, btSoulCh): append only. UNDERTALE Old places it in the AAC text slot instead
       (UT_COLD_TEXT, .aacout.text.btchoice, aacout.cmake). */
    *(.text_btchoice)
    *(.text_popuphome)
    *(.rodata.popuphome_in_text)
    *z_popup_home.o(.rodata .rodata.*)
    *(.text_undlg_speech)
    /* options3ds: New's page code; Old uses the AAC text slot through ctr_place.h. */
    *(.text_opt3ds)
    /* promobugs: screenshot notices retain dialogue ownership and screen targets. */
    *(.text_promonotice)
    /* framelead (ctr_frame_pacer.c's end): placed per model, UNDERTALE Old only, so on Old
       UT_COLD_TEXT puts it in the AAC text slot (.aacout.text.framelead, aacout.cmake) and no other build has it: this
       selector is empty everywhere (kept for the per_model pair, late_order.py). */
    *(.text_framelead)
    /* Dates: the room-scene seam tail, after existing text on both models. */
    *(.text_datesplit)
    /* smoothold: copy sprites and text joining held runs of fine draws (ctr_renderer.c's end: the five
       CtrRenderer_smo* wrappers ctrDrawSprite, drawTextImpl and addHoldDraw call); UNDERTALE only, empty in DELTARUNE;
       append only. */
    *(.text_smoothold)
    /* bstall: named Old capacity override; ordinary late text on both models; append only. */
    *(.text_bstall)
    /* smartcompact (UT): the ensure test, the drawSprite fold (z_smartcompact.c) and the cull
       (ctr_renderer.c's helper-only end, utwindow_compile.py); append only. */
    *(.text_smartcompact)
    /* shotpure S-3: bench/dev target copies and read-only publication snapshots. */
    *(.text_shotepoch)
    *(.rodata_shotepoch)
    /* rxpersist (both games): rooms' persistent flags back to data.win's at a restart (runner.c's
       end; Runner_handlePendingRoomChange calls it); appended before the test-only repack inputs. */
    *(.text_rxpersist)
    /* tallq (UT): the tall space's short way for a plain arena sprite (z_battlesplit.c's end);
       append only. */
    *(.text_tallq)
    /* tallq v2 (UT): the shift's no-change test (ctr_renderer.c's end); after .text_tallq so that
       tallq v1's code keeps its place; append only. */
    *(.text_tallq2)
    /* firebreak (fine runs, UNDERTALE Old only; ctr_renderer.c's end): a run of one fine sprite proved at the
       renderer's own table and drawn without the outer tables; append only. Empty in every other build. */
    *(.text_firebreak)
    /* fbrtall (bstall's strip): CtrBattlesplit_tallKeeps (UNDERTALE, both
       models) and, on UNDERTALE Old, CtrBattlesplit_stripOn and ctr_fbrtall.c's run wrappers; append only. Empty in
       DELTARUNE. */
    *(.text_fbrtall)
    /* fbrl2: a tall frame's moved fine run drawn in the run: ctr_fbrtall.c's run
       entries and z_battlesplit.c's CtrBattlesplit_runMoves and CtrBattlesplit_tallRecord (UNDERTALE Old); append only.
       Empty in every other build. */
    *(.text_fbrl2)
    *(.text_gameoverwait)
    *(.text_benchwindow)
    /* UT: the battle split's straddle cut, moved with the lift in a tall frame (z_battlesplit.c's end;
       bsTallApply's shift call names it); append only. */
    *(.text_asgtrident)
    /* UT: the MERCY smash's trident on Split's longer path (z_battlesplit.c's end; drawViews'
       bsClearLayerTq call names bsClearLayerSm); append only. */
    *(.text_asgsmash)
    /* castnext (UT): the cast roll's next song and a late read-ahead ring (ctr_castnext.inc);
       code on both models (a named Old capacity override, ctr_place.h; its one string is Old's AAC text); append
       only. */
    *(.text_castnext)
    *(.text_g45ghost)
    /* froghint (UT): the Ruins Froggit's 3DS Mode hint (z_froghint.c: its code, then its text and guards);
       append only. */
    /* Keep the original length-check slot before the remaining functions. */
    __froghint_start = .;
    *(.text_froghint_known)
    . = DEFINED(CtrFroghint_register) ? __froghint_start + 0xf8 : .;
    *(.text_froghint)
    *(.rodata_froghint)
    *(.text_benchclose)
    *(.rodata_benchclose)
    /* action_move: keep the original VM entry and append the GM 1.4 implementation,
       including the header's out-of-line conversions and compiler-generated constants. */
    *(.text_action_move_exact)
    *(.rodata_action_move_exact)
    *z_action_move_exact.o(.text .text.* .rodata .rodata.*)
    /* optbugs: the Options menu's close clears the default blank console in one pass (else libctru's clear),
       and the Smoothing rows say when Crisp data or a preview is unavailable (ctr_ctrlui.c's and z_smalltext.c's
       ends; builderx_compile.py's route_optbugs); after action_move, last before the test-only
       repack inputs; append only. */
    *(.text_optbugs)
    *(.rodata_optbugs)
    /* audhandle (UT): game-step audio handle queries (ctr_audhandle.inc, included by ctr_audio_system.c);
       after optbugs; append only. */
    *(.text.late.audhandle)
    /* bsseam (UT): Split arena draws composed at one lift before the stationary HUD (z_battlesplit.c's
       .text_bsseam); after audhandle; append only. */
    *(.text_bsseam)
    /* asgfloor (UT): a scene's floor entries keep their PC rows in the Split's tall frames (z_battlesplit.c's
       end; two calls name its functions); after bsg80flash; append only. */
    *(.text_asgfloor)
    /* exitcrash: DELTARUNE's graphics readiness guard (z_argcrash.c); after asgfloor. */
    *(.text.late.exitcrash)
    *(.text_shopmove)
    /* Native view clip for the reviewed Split hazards. */
    *(.text_row0hazards)
    *(.text_varscopebench)
    *(.rodata_varscopebench)
    *(.text_splitall_g100_corner)
    *(.text_bottomrgb8)
    *(.rodata_bottomrgb8)
    *(.text_midfight)
    *(.rodata_midfight)
    *(.text_splitall_undyne_corner)
    *(.repack_test)
    *(.repack_test_ro)
    /* UNDERTALE dev captures only. Leave every existing late input at its linked address. */
    *(.text_drawsnap_off)
    *(.text_midpending)
    *(.text_rgb8inval)
    *(.text_midparents)
    *(.text_midfps)
    *(.text_froghint_digest)
    *(.text_pacerboot)
    *(.text_storyhitch)
    *(.text_storyhitch_tail)
    *(.rodata_storyhitch_tail)
    *(.text_midrefusal)
    *(.text_midboxrefusal)
    *(.text_midopenrefusal)
    *(.text_splitall_undyne_guard)
    /* drawbasepmu (Old UNDERTALE lab): probe code and compiler-emitted constants. */
    *(.text_drawbasepmu)
    *ctr_drawbase_pmu.o(.rodata .rodata.*)
    /* instpool (appended; UNDERTALE only, empty in DELTARUNE): the Instance block list and its one message. */
    *(.text_instpool)
    *(.rodata_instpool_in_text)
    /* cdtopup (appended; UNDERTALE only, empty in DELTARUNE): the pools' top-up after a Step that made no
       instance (colline_gm14.c's end), the pacer's clock for it, the counts' [pool] line and its messages. */
    *(.text_cdtopup)
    *(.rodata_cdtopup_in_text)
    /* Optional UNDERTALE Draw probes. */
    *(.text_asgprobefix)
    *(.rodata_asgprobefix)
    *(.text_utashadow)
    *(.rodata_utashadow)
    *(.text_storyhitch_heap_skip)
    *(.rodata_storyhitch_heap_skip)
    /* savewarn (UNDERTALE only, empty in DELTARUNE): a failed save pauses the game for its
       warning while the game has the bottom screen, and the count of Split frames to no screen (z_savewarn.c); then
       its test word's on-demand failure (build.sh savefail; empty in every other build); append only. */
    *(.text_savewarn)
    *(.rodata_savewarn_in_text)
    *(.text_savewarntest)
    *(.rodata_savewarntest_in_text)
    /* Exit link cancellation and connection setup (development builds). */
    *(.text_exitstuck)
    *(.text_rosawatch)
    *(.rodata_rosawatch)
    *(.text_inputaudit)
    *(.rodata_inputaudit)
    *(.text_silentaudit*)
    *(.rodata_silentaudit*)
    *z_silentaudit.o(.rodata .rodata.*)
    *(.text_fallscan)
    *(.rodata_fallscan)
    *ctr_fallback.o(.rodata .rodata.*)
    *(.text_sansmusic)
    *(.rodata_sansmusic_in_text)
    *(.text_middate)
    *(.text_splitall_stylus_defer)
    *(.text_splitall_steered)
    /* scissorwrap (appended; both games): C3D_SetScissor's link wrap, which sends an empty scissor at
       column 0 or the first PICA row as one no pixel passes (z_scissorwrap.c). No constants in a release build. */
    *(.text_scissorwrap)
    /* taphold (UNDERTALE only): the frame-stamped hold lives beyond the original btswitch entry points. */
    *(.text_taphold)
    *(.text_substrcursor)
    *(.rodata_substrcursor)
    *z_substrcursor.o(.text .text.* .rodata .rodata.*)
    *(.text_storyhitch_report)
    *(.rodata_storyhitch_report)
    *(.text_opera_petal)
    *(.rodata_opera_petal_in_text)
    /* benchsilent (UNDERTALE public builds only, empty elsewhere): the bench-file guard's BENCHFILE_IGNORED line
       (z_public_benchfile.c's __wrap_CtrWatchdog_start and its message); appended, so no earlier late code moves. */
    *(.text_benchsilent)
    *(.rodata_benchsilent_in_text)
    *(.text_benchpanel)
    /* reacttouch (UNDERTALE only, empty in DELTARUNE): a quick fight (the overworld's spears and lasers)
       with the game on top stays on the top screen, z_battlesplit.c's and z_battletouch.c's ends; no constants;
       appended, so no earlier late code moves. */
    *(.text_reacttouch)
    /* audioid (UNDERTALE only, empty in DELTARUNE): the voice claims' refusal and stolen-stream counters, their
       [audit] window publisher (ctr_audioid.inc, included by ctr_audio_system.c) and its formats; appended, so no
       earlier late code moves. Its counts are .bss_audioid, below. */
    *(.text_audioid)
    *(.rodata_audioid_in_text)
    /* audiolock (UNDERTALE Old only, empty elsewhere): the game thread's blocked audio lock takes and their [audit]
       lines (ctr_audiolock.inc, included by ctr_audio_system.c) and its formats; appended, so no earlier late code
       moves. Its counts are .bss_audiolock, below. */
    *(.text_audiolock)
    *(.rodata_audiolock_in_text)
    /* Native grid rounding, with both original VM entry slots retained. */
    *(.text_round_gm14)
    *z_round_gm14.o(.text .text.* .rodata .rodata.*)
    *(.text_gamedir_log_rotation)
    /* selectland: dismiss the first-boot options hint and retire its idle-page paint on room entry. */
    *(.text_selectland)
    *(.rodata_selectland)
    /* magicrow (UNDERTALE's Magic smoothing: ctr_magic.c, ctr_magic_legacy.inc, ctr_krsharp.c's and
       z_battlesplit.c's Magic entries); its constants are .rodata_magicrow, below. Appended, so no earlier late code
       moves. */
    *(.text_magicrow)
    /* magicmenu (UNDERTALE only): the Smoothing page's Magic help captions (ctr_optmenu.c), longer than the pinned
       Bones slots; appended after magicrow, so no earlier late code moves. */
    *(.rodata_magicmenu)
    *(.text_fpshonest)
    *(.rodata_fpshonest_in_text)
    *(.text_fpshonest_followup)
    /* exitsend (both games' development builds, CTRPORT_LAB_EXIT_LINK): the exit's cancel check for a link send
       (ctr_log.c linkSendCancellable). It sat inside linkSend, ordinary text, and moved DELTARUNE Old's pinned hot
       functions 24 B; here linkSend keeps its code and release builds link nothing. Appended. */
    *(.text_exitsend)
    /* gameclock (both games): the game's clock leaves out every frame
       not stepped and every stretch away (HOME Menu, sleep, an applet) (z_gameclock.c): its per-frame part here, the
       rest in .text.cold (below); append only. */
    *(.text_gameclock)
    *(.text_stockscissor)
    *(.text.C3D_GetFrameBuf)
    *(.text_stockfade)
    *(.text_benchclock)
    /* memreclaim: the sound plan worker's heap read buffer and its one warning
       (ctr_audio_system.c's usPieceAlloc, every build with the worker); then, UNDERTALE Old only, the links that give
       back memory held for nothing (z_memreclaim.c: the original 2DS's top screen buffers, the data file's stdio
       buffer, the code locals, giant one-shot bytecode) and their formats; then its test word's stack census (build.sh
       stackpeak; empty in every other build); appended, so no earlier late code moves. Its state is .bss_memreclaim,
       below. */
    *(.text_memreclaim)
    *(.rodata_memreclaim_in_text)
    *(.text_memreclaimtest)
    *(.rodata_memreclaimtest_in_text)
    /* asgstep (UNDERTALE only, empty in DELTARUNE and noasgstep builds): Asgore's fire bullets' Step
       taken without the event's set-up, and the motion trig memo (engine/src/z_asgstep.c); its statics are
       .bss_asgstep, below. Appended, so no earlier late code moves. */
    *(.text_asgstep)
    *(.rodata_asgstep)
    *(.text_asgbind)
    *(.rodata_asgbind)
    /* UNDERTALE performance counters, window reporters and formats. Use the existing late reserve. */
    *(.text_perfsignals)
    *(.text_perfsignals_cold)
    *(.rodata_perfsignals_in_text)
    /* tracesend (both games): exit-file planning, bounded checksum and send, and the snapshot log format. */
    *(.text_tracesend)
    *(.rodata_tracesend)
    /* Old UNDERTALE startup trial helpers. Empty unless the lab build enables storepackboot. */
    *(.text_storepackboot)
    /* Loose SFX pack open for development and the retained builder. Empty with the published RomFS pack. */
    *(.text_storepackdev)
    *(.text_vertex_ring)
    *(.rodata_vertex_ring)
    /* UNDERTALE's setup notices run before gameplay. */
    *(.text_dropin)
    *(.text_benchbottom)
    /* sdboot (UNDERTALE only, empty in DELTARUNE): the watchdog's startup line and its stale
       hang.txt deleted only when the game folder's listing may hold it, and data.win's sparse ROOM reads (z_gamedir.c's
       end). Its code is here on both models (Old uses a named capacity override in ctr_place.h); its
       constants (UT_COLD_TEXT_CONST) here on New, in the AAC text slot on Old (.aacout.text.sdboot, aacout.cmake).
       Appended, so no earlier late code moves. */
    *(.text_sdboot)
    /* m0rec (a recorder build only, empty otherwise). Above stripfront and drawpath: drawpath must
       stay directly before smartsprite, and seamavg and smartgate directly before the composer tail. */
    *(.text_m0rec)
    /* lever1 (UT Old, a CTRPORT_LEVER1 measurement build only; empty otherwise): turned fine runs
       (diag/ctr_lever1.inc at ctr_renderer.c's end), with its constants. Above the composer tail, beside m0rec for the
       same reason. */
    *(.text_lever1)
    *(.rodata_lever1)
    /* stripfront (UT Old, a build with build.sh's stripfront word only; empty otherwise):
       the Draw front of Asriel's strips (z_stripfront.c), with its constants (late constants have no room). Above the
       composer tail, as every unit. Its .rodata.* (the compiler's string pools) go to .late.text.stripfront below. */
    *(.text_stripfront)
    *(.rodata_stripfront)
    *z_stripfront.o(.text .text.* .rodata)
    /* drawpath (UT, a CTRPORT_DRAWPATH build only; empty otherwise): the place-a-piece interface's backend 2
       (ctr_renderer.c's ctr_drawpath.inc). Above the composer tail, like every other unit. */
    *(.text_drawpath)
    /* smartsprite (UNDERTALE): the fine path's multi-tile test (ctr_renderer.c's ssFineDraw). Above the
       composer tail, as every unit. */
    *(.text_smartsprite)
    /* seam L3 (after smartsprite; optimized UNDERTALE builds with the seam copy, empty elsewhere):
       seamTiles' ensure calls skipped where they would change nothing. ctr_renderer.c's helper-only end
       (utwindow_compile.py's route_seamavg), reached through the call seamTiles already makes. */
    *(.text_seamavg)
    /* L2's gate (after seam L3; optimized UNDERTALE Old builds, empty elsewhere): emitPageRegionVisible's
       call of thinruleAveraged refused before the call for a turned quad. ctr_renderer.c's helper-only end
       (utwindow_compile.py's route_smartgate). */
    *(.text_smartgate)

    *(.text_stepmotion)
    *(.text_stepbbox)
    *(.text_stepangle)
    /* Exact Step's bytecode comparison table stays with its late code. */
    *z_step_angle.o(.rodata .rodata.*)
    /* Waving-row lab prototype. No inputs in either release. */
    *(.text_waverbatch)
    *z_ctr_waverbatch.o(.rodata .rodata.*)
    *z_battlesplit.o(.rodata_waverbatch)
    /* Normal Undyne's legacy strip keeps its records and omits Bottom-only projectile ink. */
    *(.text_undynebottom)
    /* exitsafe: the quit chord's accounting, the shared exit and the worker fatal's
       display, with their constants. Placed above listflush, which stays the last unit. */
    *(.text_exitsafe_quit)
    *(.text_exitsafe_exit)
    *(.rodata_exitsafe_exit)
    *(.text_exitsafe_fatal)
    *(.rodata_exitsafe_fatal)
    /* btdrag (drag-to-move, z_battletouch.c's end): its code here on
       both models (on Old a named capacity override, ctr_place.h, as castnext and sdboot), its constants
       (UT_COLD_TEXT_CONST) here on New and in the AAC text slot on Old (.aacout.text.btdrag, aacout.cmake). Above
       listflush, which stays the last unit. Its state is .bss_btdrag_late. */
    *(.text_btdrag)
    /* REND2 target barriers, with lab-only clear controls and counters. */
    *(.text_rend2)
    *(.text_rend2_lab)
    *(.rodata_rend2)
    /* asgstep8 (UNDERTALE only, empty in DELTARUNE): the step cleanup's draw-list fast keep
       and its two link wraps (runner.c's end); its statics are .bss_asgstep8, below. Above listflush, which stays
       the last unit. */
    *(.text_asgstep8)
    *(.rodata_asgstep8)
    /* Options settings transaction and preservation of keys owned by other builds. */
    *(.text_settings_edit)
    *(.rodata_settings_edit)
    /* settingsline (UNDERTALE builds without CTRPORT_RELEASE_SOURCE_URL only, empty in every
       public and builder build): z_settingsline.c, the boot log line that says which settings.ini a run started
       with (byte count and SHA-256), and its strings. After the units above, so none moves; above listflush, which
       stays the last unit. twocam's and twocamspec's sections go in .late.twocam below (the tcreserve area),
       never here. */
    *(.text_settingsline)
    *(.rodata_settingsline)
    /* held timing (CTRPORT_PLAY_TEST_BOOT playtest builds only, empty in every
       release): the [held] line's replacement-frame timings (ctr_gpu_queue.c's end) and their constants. After the
       units above, so none moves; above listflush, which stays the last unit (test_gpu_cache_writers.py). */
    *(.text_held_timing)
    *(.rodata_held_timing)
    /* listflush (a build with build.sh's listflush word only, empty otherwise): ctr_listflush.c,
       all of the product form's new code (ctr_gpu_queue.c and ctr_memory.c only change call targets).
       Late text on every model (ctr_place.h's named Old override); UNDERTALE Old's AAC slot holds its one string. The
       last unit (test_gpu_cache_writers.py): empty without the word, so a listflush
       build moves no address a build without it has. Its first place (after splitall_pet) moved every later unit by
       its size in DELTARUNE Old's listflush build. A new unit goes above this comment. */
    *(.text_listflush)
    /* PLAY_TEXT_INPUTS */
    /* COMPOSER TAIL. Everything from this comment to the section's end belongs to the composer's test
       build (build.sh m0b; CTRPORT_M0B): the adapter on the Split route (z_battlesplit.c's diag/ctr_m0b.inc), the
       composer itself (engine/src/compose/compose.c) and the adapter's short path, linked right after the composer's
       hot code, which is all it calls for a draw. Every other build links nothing here: the four inputs match no
       section, so the tail is empty and takes no address (check_layout.py --composer-tail-empty proves it per build).
       Units append ABOVE this comment, never below it: a unit placed below would sit after the composer's code in
       an m0b build and before nothing in any other, and the two lines' late orders would part again.
       tools/analysis/late-order.json's composer_tail and tools/release/test_gogut_late_order.py pin the rule. */
    *(.text_m0b)
    *(.text.compose_cold)
    *(.text.compose_hot)
    *(.text_m0b_lean)
  }
  /* stripfront: z_stripfront.o's .rodata.* (string pools, SHF_MERGE), after the late text and inside its count. ld
     merges every mergeable input of one kind within an output section, so in .late.text the front's pools took
     libctru's "soc" (.rodata.recvfrom.str1.4) and z_writerfront.o's "en" (.rodata.str1.1) out of their own inputs and
     moved the late code after them by 4-8 B. Here they merge only with each other. -fno-merge-constants does not stop
     it: the front's optimize("Os") functions turn merging back on for the whole unit (devkitARM GCC 16.1). Matches
     nothing in every other build, so the section is empty and takes no address. */
  .late.text.stripfront . : { *z_stripfront.o(.rodata.*) }
  /* MUSAHEAD AREA (musahead): the encounter music
     opener's code and constants (ctr_audio_system.c's and z_musahead.c's ends; UNDERTALE only, empty in DELTARUNE).
     Its own output section after the stripfront pools, so it appends to every late input of the release recipe
     (play inputs, composer tail, pools) and moves none of them. The two-camera area stays last after it. Only these
     two inputs, and only here (tools/analysis/late-order.json "release_areas", late_order.check_twocam_area). */
  .late.text.musahead . :
  {
    *(.text_musahead)
    *(.rodata_musahead)
  }
  /* PRESENTPUB AREA (presentpub's ship form, a release_areas entry): every
     CTRPORT_DRAWPATH build defines CTRPORT_PRESENTPUB, a release with the draw path included, so its code is post-freeze
     late code in a release: the composed route's bottom spare-page owner, gate and intent (ctr_gpu_queue.c,
     ctr_frame_pacer.c, z_battlesplit.c). Its own output section after the musahead area, so it moves none of the
     frozen late inputs; the two-camera area stays last (tools/analysis/late-order.json "release_areas"). */
  .late.text.presentpub . :
  {
    *(.text_presentpub)
    *(.rodata_presentpub_in_text)
  }
  /* G20ORIG AREA (UNDERTALE only, empty in DELTARUNE): the PC's raster
     where a scale isn't whole (ctr_renderer.c): emitPageRegionVisible's tile dispatch g20origRegionTiles and its
     per-tile draw on the raster g20origRasterTiles (REGION_TILES selects the dispatch without changing warm code).
     Use a dedicated output section after presentpub rather than inserting late text before listflush,
     so the existing late input order stays fixed. */
  .late.text.g20orig . :
  {
    *(.text_g20orig)
  }
  /* GSPSWAP AREA (UNDERTALE only, empty in DELTARUNE): the
     counter font's texel table that main builds and the swap's paint reads (z_gspglyph.c), ctr_optmenu.c's spareBase
     slot for its state save, and the bodies of the late functions gspswap changed (glyphsafeReady, fps75Texel and
     argui's prefetch and console-flush wraps); the original slots branch here so no earlier late function moves.
     Use a dedicated output section after g20orig. The selector uses late_order's single-object form,
     so these inputs need not be inserted before listflush.
     z_gspglyph.o's .rodata only: it names its strings (.rodata_gspswap_in_text), so no SHF_MERGE pool joins here. */
  .late.text.gspswap . :
  {
    *(.text_gspswap)
    *(.rodata_gspswap_in_text)
    *z_gspglyph.o(.text .text.* .rodata)
  }
  /* DLGHOME AREA (UNDERTALE only, empty in DELTARUNE): the News Report
     word handoff's renderer route (z_undlg_speech.c's ctr_dlghome.inc, CtrDlghome_redirects and its helpers).
     Its constants are late constants (.rodata_dlghome, the end of .late.rodata). Its own
     output section after gspswap instead of inserting its text before
     listflush. */
  .late.text.dlghome . :
  {
    *(.text_dlghome)
  }
  /* GAMEOVERLATE AREA (UNDERTALE only, empty in DELTARUNE): game
     over's new code and constants (ctr_gameoverscreen.inc's GO_LATE_CODE / GO_LATE_DATA, and in CTRPORT_M0B builds
     z_battlesplit.c's CtrBattlesplit_gameoverTouch). Use a dedicated output section after dlghome rather than inserting a two-section selector
     before listflush. */
  .late.text.gameoverlate . :
  {
    *(.text_gameoverlate)
    *(.rodata_gameoverlate)
  }
  /* LIVELIST AREA (UNDERTALE only, empty in DELTARUNE): the event
     slots' lists of responders that have instances, their one full scan and their upkeep (engine/src/z_livelist.c),
     then its out-of-memory message (.rodata_livelist rides after .text_livelist); its statics are .bss_livelist, in
     late .bss. Always on in UNDERTALE, so post-freeze late code in a release: its own output section after the
     gameoverlate area, avoiding insertion ahead of the composer tail. */
  .late.text.livelist . :
  {
    *(.text_livelist)
    *(.rodata_livelist)
  }
  /* UNDERTALE settings validation and savewarn diagnostics. */
  .late.text.utfix1130 . :
  {
    *(.text_utfix1130)
    *(.rodata_utfix1130)
  }
  /* Held-frame scanout sampler. Keep its code and constants clear of the frozen late text. */
  .late.text.heldblack . :
  {
    *(.text_heldblack)
    *(.text_heldblack.constants)
  }
  /* UNDERTALE Stats TIMINGS: append after the released music area and before the final two-camera area. */
  .late.text.statsline . :
  {
    *(.text_statsline)
    *(.rodata_statsline)
  }
  /* CODEREADS AREA: the post-submit UNDERTALE audit and its reason string. Empty in DELTARUNE. */
  .late.text.codereads . :
  {
    *(.text_roomprefetchaudit)
    *(.rodata_roomprefetchaudit)
  }
  /* Battle stylus default-sprite dispatch follows the encounter music opener. */
  .late.text.stylus2 . :
  {
    *(.text_btdrag_route)
  }
  /* The benchmark status painter runs when a scene starts or finishes. */
  .late.text.relperf . :
  {
    *(.text_benchstatus)
    *(.rodata_benchstatus)
  }
  .late.text.touchorig . :
  {
    *(.text_touchorig)
    *(.text_touchorig_gameover)
    *(.text_touchorig_stockfade)
    *(.rodata_touchorig_in_text)
    *(.rodata_touchorig)
  }
  /* The in-battle Options pending star, one glyph beyond each page's widest value (z_battletouch.c mfDrawStar). */
  .late.text.midstarcolumn . :
  {
    *(.text_midstarcolumn)
  }
  /* Options closed over bottom-screen dialogue: the box put back at once (ctr_renderer.c CtrUiclose_yield). */
  .late.text.uiclose . :
  {
    *(.text_uiclose)
  }
  /* utfix2 (UNDERTALE only, empty in DELTARUNE): the glyph skip's EXPECTED FALLBACK / UNEXPECTED lines
     (z_glyphfallback.c, reached through --wrap) and their strings. Its state is 13 B of .data_utfix2. */
  .late.text.utfix2 . :
  {
    *(.text_utfix2)
    *(.rodata_utfix2)
  }
  /* Madjick's confusion mirrors the stylus (z_battletouch.c), and the FPS counter's place on the
     Debug page (ctr_optmenu.c). Menu code runs only while the options menu is open; the stylus code only in a defence
     with Menus and SOUL. */
  .late.text.uifix3 . :
  {
    *(.text_uifix3)
    *(.rodata_uifix3)
  }
  .late.text.hudslash . :
  {
    *(.text_hudslash)
  }
  .late.text.bootreads . :
  {
    *(.text_bootreads)
    *(.rodata_bootreads)
  }
  .late.text.undynecrisp . :
  {
    *(.text_undynecrisp)
    *(.rodata_undynecrisp_in_text)
  }
  /* HEAT AREA: Pyrope's Heat source replay (ctr_drawpath_heat.inc), after the other late
     areas, so no earlier late text moves. */
  .late.text.heat . :
  {
    *(.text_heat)
    *(.rodata_heat)
    *(.rodata.heat)
  }
  /* LINGER REPAIR (r16linger): Step admission and the taken copy's resolver, after the existing release areas. */
  .late.text.r16linger . :
  {
    *(.text_r16linger)
  }
  /* G20 rectangle fill and lattice checks, after the frozen renderer inputs. */
  .late.text.r16rect . :
  {
    *(.text_r16rect)
  }
  .late.text.textship . :
  {
    *(.text_textship)
    *(.rodata_textship)
  }
  /* metfire (UNDERTALE only, empty in DELTARUNE): the Mettaton prompt's idle paint without the console wait,
     its step and the console-use count's two wraps (z_battletouch.c btMfStep). Runs each Step of the prompt's turns. */
  .late.text.metfire . :
  {
    *(.text_metfire)
  }
  /* A0621: a 2x-pixel text line's start by its Draw, the PC's on an Original one (ctr_renderer.c CtrTextpc_lineDelta, origgate). */
  .late.text.textpc . :
  {
    *(.text_textpc)
  }
  /* The bench's variable lookup by hash before its walk of the data file's entries (bench_script.c's end, omegahold;
     UNDERTALE only, empty in DELTARUNE). */
  .late.text.omegahold . :
  {
    *(.text_omegahold)
  }
  .late.text.floweyentry . :
  {
    *(.text_floweyentry)
    *(.rodata_floweyentry_in_text)
  }
  /* Opening Flowey's stylus lesson. */
  .late.text.battletouchhint_intro . :
  {
    *(.text_battletouchhint_intro)
    *(.rodata_battletouchhint_intro)
  }
  /* origfall (UNDERTALE only): account for resident sound-plan copies in ctr_sfxdup.inc. */
  .late.text.sfxdup . :
  {
    *(.text_sfxdup)
    *(.rodata_sfxdup)
  }
  /* twintap: Original's twin, when it is up, its view and its present's receipt (z_battletouch.c,
     z_touch_original.c, ctr_renderer.c). */
  .late.text.twintap . :
  {
    *(.text_twintap)
  }
  .late.text.uifix4 . :
  {
    *(.text_uifix4)
    *(.rodata_uifix4)
  }
  .late.text.uifix5 . :
  {
    *(.text_uifix5)
    *(.rodata_uifix5)
  }
  .late.text.presets . :
  {
    *(.text_presets)
    *(.rodata_presets)
  }
  .late.text.uifix5numbers . :
  {
    *(.text_uifix5numbers)
  }
  .late.text.uifix5rgb8 . :
  {
    *(.text_uifix5rgb8)
  }
  /* BORDERRUN AREA (UNDERTALE Old only, empty elsewhere): engine/src/z_borderrun.c, the border
     run (a run of border-self walls worked out and drawn at the first one's call, the later walls' events passed by)
     and its log lines. Give it an output section after the registered release areas instead of inserting
     it above the composer tail; insertion there moved every later
     late input). */
  .late.text.borderrun . :
  {
    *(.text_borderrun)
    *(.rodata_borderrun_in_text)
  }
  /* CDPOOL AREA (UNDERTALE Old only, empty elsewhere): platform/3ds/source/z_cdpool.c,
     the table pools' copies at 80 tables a size (colline_gm14.c's three keep their places), and the top-up's string.
     Its own output section follows the borderrun area. */
  .late.text.cdpool . :
  {
    *(.text_cdpool)
    *(.rodata_cdpool_in_text)
  }
  /* TWO-CAMERA AREA: the two-camera code gets one reserved
     area of its own, so it can grow without moving other code. The two-camera Split's code and constants and
     nothing else: twocam (engine/src/twocam/twocam.c, compose.c's Compose_cameraPlace, diag/ctr_m0b_twocam.inc,
     ctr_drawpath_twocam.inc) and twocamspec (twocamspec.c, compose.c's Compose_framePlaces/Compose_specPlace).
     Here, after the composer tail, the stripfront pools and the registered release areas, so the
     area moves no hot code. Only the post-camera areas below follow it, and in a release they start at its fixed end.
     Its size is fixed: the content pads to __twocam_limit, and the ASSERT below stops the link when the content
     outgrows it (an ld ASSERT cannot print a number: __twocam_overflow in release-link.map is the excess in bytes).
     CMake puts the area's size in TWOCAM_AREA and TWOCAM_CAP for an UNDERTALE release with CTRPORT_TWOCAM; every other build
     pads nothing and has no cap (a lab build's two-camera code carries its probes and counters, and packs). Without
     CTRPORT_TWOCAM the four inputs match nothing: the section is empty and takes no address. A two-camera input
     section goes here, never in .late.text (tools/analysis/late-order.json "twocam_area"). */
  .late.twocam . :
  {
    __twocam_start = ABSOLUTE(.);
    *(.text_twocam)
    *(.rodata_twocam)
    *(.text_twocamspec)
    *(.rodata_twocamspec)
    __twocam_end = ABSOLUTE(.);
    . += __twocam_end - __twocam_start < /* TWOCAM_AREA */ 0 ? /* TWOCAM_AREA */ 0 - (__twocam_end - __twocam_start) : 0;
    __twocam_limit = ABSOLUTE(.);
  }
  /* POST-CAMERA AREAS (late-order.json "post_camera_areas"):
     opt-in late code of units that land after the camera area, one output section .late.text.<name> each, in the
     registry's order, after the camera's reserved end (__twocam_limit) and before __late_text_end. A release pads the
     camera area to its fixed size, so an area here moves neither it nor any input before it. A unit that is not in the
     build links nothing here: its section is empty, ld drops it, and the link is byte for byte the one without it.
     Each starts at the location counter, as every late area does; never ALIGN(4) for its address: ld moves the
     location counter for it even when the area is empty and dropped, and __twocam_limit is odd on UNDERTALE Old (its
     start follows cdpool's 107 B of string constants), so the unselected Old link's reserve moved by 1 B. The first
     input's own alignment pads inside the section (1 B on Old), and every function stays aligned.
     The late text reserve's ASSERT below stops a link whose areas overflow it; check_layout.py refuses an unlisted
     section after the camera, an area out of order or one past __late_text_limit. A new area appends after the last.
     fadefix (UNDERTALE only): utfade's door black (ctr_frame_pacer.c's CtrFadefix_black) and the song guesses'
     table (ctr_loadaudio_mix.inc's CtrFadefix_songs, which replaced CtrLoadmix_songs; that one keeps its place).
     origfield (UNDERTALE only): Original's lower screen following the turn,
     its frame and the twin's stroke.
     origsans (UNDERTALE only): Sans's menu bones and escape with the buttons on the lower screen
     and Sans's rows of the generated draw table; its statics are .late.bss's .bss_origsans, after the camera's.
     soulpick (UNDERTALE only): choosing an option with a free SOUL.
     holdon (UNDERTALE only): the owed key queue's merged count (z_inputlate.c), linked by a release since its
     composer holds are live.
     slamghost (UNDERTALE only): the Trackpad target riding the game's slam (z_battletouch.c's btSlamRide);
     its statics are .late.bss's .bss_slamghost, after origsans's.
     roomcache (UNDERTALE only): the last 4 rooms' payload bytes in a 64 KB heap arena
     (z_roomcache.c); its 4 B arena pointer is .late.bss's .bss_roomcache, after slamghost's.
     kick (UNDERTALE two-camera builds with the strip run only): K's queue half (ctr_gpu_twocam.inc, included at
     ctr_gpu_queue.c's end), the frame's lists handed to the GPU mid-frame; it no longer fits the camera's fixed area.
     origfade (UNDERTALE only): Original's battle box cross-fade and entry glide with their rows; the shipped
     functions they change in the origfield area keep their places and sizes as slots that branch here.
     camdraw (a CTRPORT_TWOCAM UNDERTALE build only; after omegafall's): the cameras' quick box for an upright
     part, its settle at a view's edge and their adapter halves (ctr_drawpath_twocam.inc, diag/ctr_m0b_twocam.inc),
     which the camera area has no room for.
     fieldpredraw (UNDERTALE only): the Bottom's growing box at a turn's start without the field's own lines;
     origfade's CtrTouchOriginal_lowerRects keeps its place and size as a slot that branches here.
     trackpadshake (UNDERTALE only): the Bottom's trackpad field and moving box follow the Top's shake, by
     its authors' writes and the drawn view's sample; the same slot branches here instead, and fieldpredraw's function
     stays as it is. Its state is .late.bss's .bss_trackpadshake, after kick's.
      trackpadgeom (UNDERTALE only): a faded battle box's sides drawn as parts that leave out what a side before
      them covers; origfade's originalTwinSprite slot calls it, and its old body stays.
      g140gate (UNDERTALE only): So Sorry's attack gate (engine/src/play/play_gate.c, its arm and settle;
     diag/ctr_m0b_gate.inc, the word and the link's wraps of Compose_endFrame and Battletouch_step, both called from
     late composer code only) and its play records (aot_play.c's gate, its plan and close, the catalog copy). Its
     state is .late.bss's .bss_g140gate, after asgroll's: the one wait (40 B) and the papers' turn-end record
      (ctr_m0b_gate.inc's m0bPapers). */
  .late.text.fadefix . :
  {
    *(.text_fadefix)
    *(.rodata_fadefix)
  }
  .late.text.origfield . :
  {
    *(.text_origfield)
    *(.rodata_origfield)
  }
  .late.text.origsans . :
  {
    *(.text_origsans)
    *(.rodata_origsans_in_text)
  }
  .late.text.holdon . :
  {
    *(.text_holdon)
  }
  .late.text.soulpick . :
  {
    *(.text_soulpick)
    *(.rodata_soulpick_in_text)
  }
  .late.text.slamghost . :
  {
    *(.text_slamghost)
  }
  .late.text.roomcache . :
  {
    *(.text_roomcache)
    *(.rodata_roomcache)
  }
  .late.text.kick . :
  {
    *(.text_kick)
    *(.rodata_kick)
  }
  .late.text.origfade . :
  {
    *(.text_origfade)
    *(.rodata_origfade)
  }
  /* Cold repeat placement on the full Split adapter; not a two-camera route. */
  .late.text.omegafall . :
  {
    *(.text_omegafall)
  }
  .late.text.camdraw . :
  {
    *(.text_camdraw)
  }
  .late.text.fieldpredraw . :
  {
    *(.text_fieldpredraw)
  }
  /* Companion fixed starts: play lookup, birth placement and its generated records. */
  .late.text.playappend . :
  {
    *(.text_playappend)
    *(.rodata_playappend_in_text)
  }
  .late.text.trackpadshake . :
  {
    *(.text_trackpadshake)
    *(.rodata_trackpadshake)
  }
  /* hgcam (UNDERTALE Split): Hyper Goner's appended hook handler (diag/ctr_m0b_hgargs.inc's
     m0bHgOver, m0bHgPreseat and their hooks), entered from the camera adapter only: the composer's own m0bHgFrame,
     m0bHeatFrame and hooks keep their places, bytes and call graph; the floor-gated ray, the box's cover and their
     entries are here, their state is .late.bss's .bss_hgcam. */
  .late.text.hgcam . :
  {
    *(.text_hgcam)
    *(.rodata_hgcam_in_text) /* the camera adapter's call table into its Hyper Goner hooks (diag/ctr_m0b_twocam.inc) */
  }
  .late.text.trackpadgeom . :
  {
    *(.text_trackpadgeom)
    *(.rodata_trackpadgeom)
  }
  /* Centred UNDERTALE shops: render code and the store-resolved site table. */
  .late.text.shopcentre . :
  {
    *(.text_shopcentre)
    *(.rodata_shopcentre)
  }
  /* optart (UNDERTALE only): the 3DS Options page picture's trackpad field, its SOUL and ghost, and the stylus
     (z_battletouch.c's o3Screen). */
  .late.text.optart . :
  {
    *(.text_optart)
    *(.rodata_optart)
  }
  /* hintsafe: the stylus hints' band rules and the log held above the FIRE prompt (z_battletouch.c), reached
     through the hint links' assembler aliases; its statics are .late.bss's .bss_hintsafe, after shopcentre's. */
  .late.text.hintsafe . :
  {
    *(.text_hintsafe)
    *(.rodata_hintsafe_in_text)
  }
  /* shoptaken: a centred shop frame the shop presented is the shop's Split, not an untaken draw-path room
     (ctr_shopcentre.inc's CtrShopCentre_endTaken, ctr_m0b.inc's CtrM0b_splitTaken); shopcentre's end calls it. */
  .late.text.shoptaken . :
  {
    *(.text_shoptaken)
  }
  /* UNDERTALE camera builds: TC_EXC_OPT's kept Draw ink and Step top (ctr_m0b_twocam.inc's end,
     z_battlesplit.o), reached by six existing calls retargeted in place (m0bExcSample, m0bExcSweep, m0bTcOperands,
     m0bTcExcursion, m0bTcUseInk); no existing function moves. Its state is M0b's heap tail, no statics. */
  .late.text.tcexcship . :
  {
    *(.text_tcexcship)
  }
  /* hintsafe2: the FIRE prompt's global turn and place (z_battletouch.c's hsFireStep, hsSwap and their
     helpers). Statics: .bss_hintsafe2. */
  .late.text.hintsafe2 . :
  {
    *(.text_hintsafe2)
  }
  /* exclean (UNDERTALE camera builds): EXC_LEAN's m0bTcLeanExc (ctr_m0b_twocam.inc, z_battlesplit.o), a
     tracked object's own sprite draw taken by its excursion rule; called from m0bTcLeanSpriteHook in the camera area.
     Appended after hintsafe2 so that no existing area moves. No data, no statics. */
  .late.text.exclean . :
  {
    *(.text_exclean)
  }
  /* asgroll: late Asgore choice, native call/lifetime wraps and their constants. State is .bss_asgroll. */
  .late.text.asgroll . :
  {
    *(.text_asgroll)
    *(.rodata_asgroll)
  }
  /* origparity (UNDERTALE only, empty in DELTARUNE): a scaled view's grid (ctr_uthud_snap.c's end), reached from
     uthud's stub in UthudSnap_resnap's place; a view that isn't scaled goes on to UthudSnap_resnap. Appended after
     asgroll so that no existing area moves. No data, no statics. */
  .late.text.origparity . :
  {
    *(.text_origparity)
  }
  /* g140gate (its note is with trackpadgeom's above): appended after origparity's so that no existing area moves. */
  .late.text.g140gate . :
  {
    *(.text_g140gate)
    *(.rodata_g140gate)
  }
  /* gosplit (UNDERTALE only): the Split Game Over (ctr_gameoverscreen.inc's GS_CODE / GS_DATA, z_layout.c's
     CtrLayout_gameoverOther and z_popbot2.c's CtrPopbot2_gameoverAllowed): the title's place, the words on the other
     screen, its light, the hand-back's scanout after a title. Earlier code keeps its bytes and places; the yield and
     room-change slots branch here, four existing calls are retargeted in place (utwindow_compile.py's
     route_gameover_split), and backStep's scanout call and z_popbot.c's first call name these. Statics: .bss_gosplit. */
  .late.text.gosplit . :
  {
    *(.text_gosplit)
    *(.rodata_gosplit)
  }
  /* phaselate: the COMPOSE_LATCH_LATE observer at the two production frame ends (ctr_m0b.inc's m0bPhaseLateEnd,
     z_battlesplit.o; G100's FIGHT turn with no flash of its own) and its T1 constants. Appended after gosplit so
     that no existing area moves. No data, no statics. */
  .late.text.phaselate . :
  {
    *(.text_phaselate)
    *(.rodata_phaselate)
  }
  /* wide3doff (UNDERTALE only, empty in DELTARUNE and in a CTRPORT_WIDE3D build): wide and 3D not offered in
     1.0 (z_wide3doff.c: the caps this version offers, and the last link before the real CtrRenderer_setDisplay, which
     refuses either), and on New z_memreclaim.c's top screen buffers (Old keeps its .text_memreclaim). Appended after
     phaselate's so that no existing area moves. Its state is .late.bss's .bss_wide3doff, after gosplit's. */
  .late.text.wide3doff . :
  {
    *(.text_wide3doff)
    *(.rodata_wide3doff)
  }
  .late.text.omegatop . :
  {
    *(.text_omegatop)
    *(.rodata_omegatop)
  }
  /* seamhalo (UNDERTALE Old's two-camera seam copies only, empty elsewhere): z_seamcopy.c's seamLosslessRing,
     the mixed copy's proof over the texels a draw from the copy can read (each converted part's ring, not its whole
     blocks); seamMixedCheck's one call is retargeted in place and the camera area's seamLossless keeps its bytes and
     place, called by nothing. Appended after the landed areas (wide3doff, omegatop) so that no existing area moves.
     No data, no statics. */
  .late.text.seamhalo . :
  {
    *(.text_seamhalo)
  }
  /* followgone (Follow deprecated): the bodies behind z_battletouch.c's same-size slots
     (stylus_scheme's load and --ini with a removed Follow's log, the 3DS Options page without SOUL control, the
     preset's step and the pending note) and their strings. Appended after seamhalo's so that no existing area moves.
     No state of its own. */
  .late.text.followgone . :
  {
    *(.text_followgone)
    *(.rodata_followgone)
  }
  /* starlever (camera builds): the pieces' ink (ctr_m0b_twocam.inc's end, z_battlesplit.o: m0bTcDrawInk, reached
     by the one call m0bTcDrawOf makes of it). Appended after followgone's so that no existing area moves. No statics. */
  .late.text.starlever . :
  {
    *(.text_starlever)
  }
  /* capanchor: the caption's create-at rows and anchor (compose.o's admission and readers, the probe module's caption,
     the adapter's appended answers, ctr_m0b_cap.o's create, asg_roll.o's composed admission catalog). Appended
     after starlever's so that no existing area moves; the frozen places keep slots that branch here. No data, no
     statics. */
  .late.text.capanchor . :
  {
    *(.text_capanchor)
    *(.rodata_capanchor)
  }
  /* newgame (UNDERTALE Old, empty elsewhere): a boot with no save loads its new-game path behind
     the loading bar (z_newgame.c, reached through z_selectland.c's and z_utstall.c's same-size calls; z_roomcache.c's
     and z_roomload.c's read-aheads at their ends). Appended after capanchor's so that no existing area moves. Its 1 B
     of state is .bss_newgame. */
  .late.text.newgame . :
  {
    *(.text_newgame)
    *(.rodata_newgame)
  }
  /* hingetransit (UNDERTALE Split play UT.ROOM.floweyx.hingespeed): the hinge-transit rule's Step code and its
     log text (engine/src/play/hinge_transit.inc, play_change.o); CtrPlay_madDummyMotion's one call reaches it. Its
     state is the flight's heap records. */
  .late.text.hingetransit . :
  {
    *(.text_hingetransit)
    *(.rodata_hingetransit_in_text)
  }
  /* Undyne's travelling colour-change swipe; appended without moving any earlier area. */
  .late.text.undyswipe . :
  {
    *(.text_undyswipe)
    *(.rodata_undyswipe)
  }
  /* w5tight (camera builds): ctr_renderer.c's CtrDrawpath_twocamQuickTight, the cameras' quick ask past a COLD or
     SYM refusal that DrawPC's own tests settle, called from the adapter's row and ink sites (ctr_m0b_twocam.inc).
     Appended after undyswipe's so that no existing area moves. No data, no statics. */
  .late.text.w5tight . :
  {
    *(.text_w5tight)
  }
  /* soulentry (m0b builds): z_battlesplit.c's encounter entry admissions (bsLatchSplitsSe, bsArmsSe), which the
     latch and the chain's arming call in place of the calls they wrap. Appended after w5tight's so that no existing
     area moves. No data, no statics. */
  .late.text.soulentry . :
  {
    *(.text_soulentry)
  }
  /* fieldfade (UNDERTALE only): the Original trackpad field held at the line widths it arrived with (no
     twitch while the Top's box moves) and the Bottom frame's opacity by the turn's fade, full at the dialogue box and
     half at the field (z_touch_original.c's end; lowerRectsNow and CtrTouchOriginal_opacity branch here). Appended
     after soulentry's so that no existing area moves. Its state is .late.bss's .bss_fieldfade, after soulentry's. */
  .late.text.fieldfade . :
  {
    *(.text_fieldfade)
  }
  /* origdust (UNDERTALE only, empty in DELTARUNE): monster dust's wide pixels (a sprite over
     120 px). z_utkill_vapor.c's wide branch behind the --wrap of Utkill_vaporDraw, z_utkill_swarm.c's wide records,
     ctr_renderer.c's per-pixel-scale batch, ctr_boxedge.c's fit without the draw and z_battlesplit.c's plain-Original
     test. Appended after fieldfade's. */
  .late.text.origdust . :
  {
    *(.text_origdust)
    *(.rodata_origdust)
  }
  /* bluejump (UNDERTALE): z_battletouch.c's blue SOUL flick (bjFlick, btBlue, btTurned) and Papyrus's jump prompt
     (btFireLine, bjGlyphs, bjFireInput, btDrFireFight). */
  .late.text.bluejump . :
  {
    *(.text_bluejump)
    *(.rodata_bluejump)
  }
  /* twinone (UNDERTALE): Original's twin menus through take2, 3DS mode's own path (z_battletouch.c's
     CtrBattletouch_twinMenus, which Battletouch_menus0 names). Appended after bluejump's so that no existing area
     moves. No data, no statics. */
  .late.text.twinone . :
  {
    *(.text_twinone)
  }
  /* cacheupgrade (both games): z_cacheupgrade.c's release-version stamp (cache/app-version.txt) and generated
     cache cleanup, after main.c's data.win check. Appended after twinone's so that no existing area moves. No data,
     no statics. */
  .late.text.cacheupgrade . :
  {
    *z_cacheupgrade.o(.text .text.* .rodata .rodata.*)
  }
  /* quickahead (UNDERTALE Old, empty elsewhere): z_btlentry.c's end, a quick battle's
     destination read during its descent, its log text, and ctr_tile_reader.c's whole-start reserve getter. Appended
     after cacheupgrade's so that no existing area moves. */
  .late.text.quickahead . :
  {
    *(.text_quickahead)
    *(.rodata_quickahead)
  }
  /* The yellow-shot tail's outlined placement and lifecycle code must follow both draw bodies. */
  .late.text.yellowshot . :
  {
    *(.post_hot.text.yellowshot)
  }
  /* NH_R11_REACT's outlined reaction-draw code (exfuse5198: Neon-X, the specials, the composer) follows both draw bodies. */
  .late.text.neonxreact . :
  {
    *(.post_hot.text.neonxreact)
  }
  /* Alphys's lab: the quiz entry cover suppresses Bottom dialogue while it is visible. */
  .late.text.quizblackout . :
  {
    *(.post_hot.text.quizblackout)
  }
  __late_text_end = ABSOLUTE(.);
  /* 192 KiB (grown in whole 4 KiB pages from 16 KiB, each time late code outgrew it): screens' options page took
     12.3 KB on every target and colflip's UNDERTALE rules 3.5 KB; then noports left UNDERTALE o3DS about 2 KB
     with tpaggrow, texcache (2.3 KB), ring reuse, rdfix2 and utgrid still to come; then typed3, contention,
     texcache F1, alarm14 and utgrid plus layerfix and colflip did not fit in
     96 KiB (UNDERTALE New had 12.5 KB left);
     then layerfix (6.4 KB) and roomload (about 15.2 KB) overflowed
     UNDERTALE's 128 KiB on Old and New (15.7 and 17.0 KB were left), with argtower (8.3 KB) and the engine levers
     still to come (bigger code is fine when it is faster). Growing this moves .rodata, .data and .bss by whole pages only (no text
     address changes): check_layout.py --expect-shift verifies section-uniform OBJECT page moves;
     inspect all remaining failures (TLS separately), and require tools/analysis/shiftproof.py PROVEN.
     DELTARUNE gets two more 4 KiB pages, 200 KiB: Old had 3223 B
     left with bggrid (4045 B) and crispart (5162 B) still to merge, and New 4491 B after bggrid with crispart to
     come. CMakeLists.txt replaces the marked size for DELTARUNE only, so UNDERTALE keeps 192 KiB and its addresses. */
  __late_text_limit = ALIGN(__late_text_start, 0x1000) + /* LATE_TEXT_RESERVE */ 0x30000;
  /* Filled with zeros so the code segment stays contiguous in the file (3dsxtool copies segments by file size). */
  /* (Addresses are unsigned, so an overflow must not reach the subtraction: the ASSERT below reports it instead.) */
  .late.text.reserve :
  {
    BYTE(0);
    . += __late_text_end < __late_text_limit ? __late_text_limit - __late_text_end - 1 : 0;
  }
  /* Shared cold code: once-per-event code (HOME/sleep, boot, a file open, the exit send), never per frame or per audio
     buffer. Append named release inputs in landing order, above the dev-only tail. After every other RX input, so nothing hot moves;
     .rodata/.data/.bss shift +0x1000 per page used. An empty section costs no page: it starts on the late reserve's
     page-aligned limit. No ?: here: ld reads an expression result inside an output section as section-relative. */
  .text.cold :
  {
    __cold_text_start = ABSOLUTE(.);
    /* The six landed selectors retain landbatch1's wildcard order. */
    *(.text.cold.bench_settings)
    *(.text.cold.gameclock)
    *(.text.cold.log_rotation)
    *(.rodata.cold.bench_settings)
    *(.rodata.cold.gameclock)
    *(.rodata.cold.log_rotation)
    *(.text.cold.storepack)
    *(.rodata.cold.storepack)
    /* Dev-only cold inputs: .text.cold.devonly.<unit> / .rodata.cold.devonly.<unit>. */
    __cold_unlisted_start = ABSOLUTE(.);
    *(.text.cold.*)
    *(.rodata.cold.*)
    __cold_unlisted_end = ABSOLUTE(.);
    __cold_text_end = ABSOLUTE(.);
    . = ALIGN(0x1000);
    __cold_text_limit = ABSOLUTE(.);
  }
  ASSERT(DEFINED(archiveUnmountAll), "exitsafe: libctru's archive unmount needs a definition")
  ASSERT(__cold_unlisted_end == __cold_unlisted_start,
         "an unlisted .text.cold/.rodata.cold input: name it in late_reserve.ld, appended last")
  ASSERT(__cold_text_start == __late_text_limit,
         "cold text does not start at the late text reserve's end")
  ASSERT(__cold_text_limit <= __cold_text_start + /* COLD_TEXT_PAGES, the 16 KiB cap */ 4 * 0x1000,
         "cold text outgrew its 16 KiB cap")
  /* sdmigrate's block keeps its bytes whatever is carved from it (z_sdmigrate.c SM_BSS_BYTES): a carve or pad
     that is wrong moves every later late static. */
  ASSERT(__sdmigrate_block_end - __sdmigrate_block_start == 0x110d,
         "sdmigrate block is not 0x110d B: a carve (z_sdmigrate.c SM_CARVE_*) or its pad is wrong")
  ASSERT(__late_text_end < __late_text_limit,
         "late code (.text.late.*) outgrew its reserve: see platform/3ds/late_reserve.ld")
  __twocam_overflow = __twocam_end - __twocam_start > /* TWOCAM_CAP */ 0x7fffffff
                      ? __twocam_end - __twocam_start - /* TWOCAM_CAP */ 0x7fffffff : 0;
  ASSERT(__twocam_end - __twocam_start <= /* TWOCAM_CAP */ 0x7fffffff,
         "two-camera area (.late.twocam) outgrew its fixed size: __twocam_overflow in release-link.map is the excess in bytes")
  /* freebytes H1 hole limits. On UNDERTALE Old CMake substitutes each hole's fixed end in the
     frozen H1 layout as <HOLE>_TEXT_LIMIT: the hole pads to its stage address mod 4096 while its start is at
     or before that end, and pads nothing when it is not (a test profile that adds late code, which packs).
     In release builds (CTRPORT_RELEASE_SOURCE_URL set) CMake also substitutes <HOLE>_TEXT_STRICT, so any
     overfilled hole stops the link whatever the overflow (the old pad < 2048 test let 2,052 B or more
     through, wrapped into the next page). Other targets: the hole's own start and end, always true. */
  ASSERT(__h1loadtime_text_gap_end <= /* H1LOADTIME_TEXT_STRICT */ __h1loadtime_text_gap_end,
         "freebytes H1: hole loadtime overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__h1coverage_text_gap_end <= /* H1COVERAGE_TEXT_STRICT */ __h1coverage_text_gap_end,
         "freebytes H1: hole coverage overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__h1utstall_text_gap_end <= /* H1UTSTALL_TEXT_STRICT */ __h1utstall_text_gap_end,
         "freebytes H1: hole utstall overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__h1bxreview_text_gap_end <= /* H1BXREVIEW_TEXT_STRICT */ __h1bxreview_text_gap_end,
         "freebytes H1: hole bxreview overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__h1relprep_text_gap_end <= /* H1RELPREP_TEXT_STRICT */ __h1relprep_text_gap_end,
         "freebytes H1: hole relprep overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__h1utloop_text_gap_end <= /* H1UTLOOP_TEXT_STRICT */ __h1utloop_text_gap_end,
         "freebytes H1: hole utloop overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__h1rend_text_gap_end <= /* H1REND_TEXT_STRICT */ __h1rend_text_gap_end,
         "freebytes H1: hole rend overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__aotlhelp_text_gap_end <= /* AOTLHELP_TEXT_STRICT */ __aotlhelp_text_gap_end,
         "freebytes H1: hole aotlhelp overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__aotlgen_text_gap_end <= /* AOTLGEN_TEXT_STRICT */ __aotlgen_text_gap_end,
         "freebytes H1: hole aotlgen overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__aotlate_text_gap_end <= /* AOTLATE_TEXT_STRICT */ __aotlate_text_gap_end,
         "freebytes H1: hole aotlate overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__utlava_text_gap_end <= /* UTLAVA_TEXT_STRICT */ __utlava_text_gap_end,
         "freebytes H1: hole utlava overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__utlhelp_text_gap_end <= /* UTLHELP_TEXT_STRICT */ __utlhelp_text_gap_end,
         "freebytes H1: hole utlhelp overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__utoldreg_text_gap_end <= /* UTOLDREG_TEXT_STRICT */ __utoldreg_text_gap_end,
         "freebytes H1: hole utoldreg overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__asgborder_text_gap_end <= /* ASGBORDER_TEXT_STRICT */ __asgborder_text_gap_end,
         "freebytes H1: hole asgborder overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__h1utasgore_text_gap_end <= __h1utasgore_sec_start || __h1utasgore_text_gap_end - __h1utasgore_sec_start <= /* H1UTASGORE_TEXT_CAP */ 0x7fffffff,
         "codediet H1: hole utasgore overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__h1packscreen_text_gap_end <= __h1packscreen_sec_start || __h1packscreen_text_gap_end - __h1packscreen_sec_start <= /* H1PACKSCREEN_TEXT_CAP */ 0x7fffffff,
         "codediet H1: hole packscreen overfilled (see platform/3ds/late_reserve.ld)")
  ASSERT(__h1battletouch_text_gap_end <= __h1battletouch_sec_start || __h1battletouch_text_gap_end - __h1battletouch_sec_start <= /* H1BATTLETOUCH_TEXT_CAP */ 0x7fffffff,
         "codediet H1: hole battletouch overfilled (see platform/3ds/late_reserve.ld)")
}
INSERT AFTER .text;

SECTIONS
{
  /* ===== Read-only data, frozen late constants: as an orphan this landed after .rodata and before the C++ unwind
     tables (.ARM.extab, .ARM.exidx, present when openh264 is linked), so it goes there. ===== */
  .heapfrag_rodata : { *(.heapfrag_rodata) }
}
INSERT BEFORE .ARM.extab;

SECTIONS
{
  /* ===== Read-only data: the features' late constants after the unwind tables (which then never move, and whose
     __exidx_end stays theirs), then the reserve up to the data page. ===== */
  .late.rodata . :
  {
    __late_rodata_start = ABSOLUTE(.);
    /* Features (append only): */
    *(.rodata.late.benchromfs)
    *(.rodata.late.sandbox)
    /* relprep: ctr_legal.o's constants (the Legal page's source URL and heading, whose size follows the release
       source URL) are last in late constants (after FREEBYTES_RODATA, below); the other files' relprep constants
       stay. Then the smallest pad (0-31 B) that keeps every later late constant on its fixed cache-line phase
       (CMake substitutes RELPREP_RODATA_PHASE, the fixed address mod 32 that follows relprep). */
    KEEP(*(EXCLUDE_FILE (*z_bottomframe*.o *ctr_legal.o) .rodata.late.relprep))
    __relprep_rodata_gap_start = ABSOLUTE(.);
    . += ((/* RELPREP_RODATA_PHASE */ 0 - __relprep_rodata_gap_start) & 31);
    __relprep_rodata_gap_end = ABSOLUTE(.);
    /* RELPREP_ROMFS_rodata */
    *(.rodata.late.loadtime)
    *(.rodata.late.colflip)
    /* colflip: the switch tables of those copies. */
    *collision_compat.o(.rodata .rodata.*)
    /* argcheck (UT late-text reclaim): in UNDERTALE collision_compat.c is not linked; its constants' place,
       same bytes (collision_gm14.c). */
    KEEP(*(.rodata.late.colflipgap))
    *(.rodata.late.heapfrag)
    /* Not listed yet: */
    *(.rodata.late.utpolish)
    /* screens (after relprep): after every late input already linked, so that none of those moves. */
    *(.rodata.late.screens)
    /* colflip: collision_gm14.c's constants, last. */
    *(.rodata.late.colflip_gm14)
    *collision_gm14.o(.rodata .rodata.*)
    /* benchromfs (after colflip_gm14): the pre-window observer, after every late input already linked. */
    *(.rodata.late.benchromfs.prewindow)
    /* noports (after benchromfs). */
    *(.rodata.late.noports3)
    /* tpaggrow (after noports). */
    *(.rodata.late.tpaggrow)
    /* contention (after tpaggrow): the Old models' tile copies in VRAM. */
    *(.rodata.late.contention)
    /* texcache (after contention): packed-copy value ranking. */
    *(.rodata.late.texcache)
    /* knfuse (after texcache): Native fusion. */
    *(.rodata.late.knfuse)
    /* coverage (after knfuse): the RomFS bench supplement and the state dump's name helper. */
    *(.rodata.late.coverage)
    /* o3titan8 (after coverage): reserved for its opt-in phase layout; empty in default builds. */
    *(.rodata.late.o3titan8)
    /* lockfix (after o3titan8): empty selectors (main's titanthrash 210e822d carries the fix). */
    *(.rodata.late.lockfix)
    /* typed3 (after lockfix): typed AOT helpers and binding validation; includes the cold
       ctrAotHostSymbols validation table. */
    KEEP(*(.rodata.late.typed3))
    /* alarm14 (after typed3): alarm_gm14.c's constants (none expected). */
    *alarm_gm14.o(.rodata .rodata.*)
    /* uthud (pixfix A, after alarm14; utgrid reverted): view_snap, UNDERTALE only. */
    *(.rodata.late.uthud)
    /* pixfix (task D, DELTARUNE only): after uthud, so that none of those moves. */
    *(.rodata.late.pixfix)
    /* exithang (after pixfix D): bounded exit, deadline and exit log (ctr_exit.c, ctr_exit_log.c). */
    *(.rodata.late.exithang)
    /* colline (colflip follow-up check, slim; after exithang): colline_gm14.c's constants, last. */
    *(.rodata.late.colline_gm14)
    *colline_gm14.o(.rodata .rodata.*)
    /* menupause (after colline): its constants. */
    *(.rodata.late.menupause)
    /* ringstart (after menupause): contention's command ring start reuse and run-on (ctr_gpu_queue.c). */
    *(.rodata.late.ringstart)
    /* argui: its constants are in the late text block, after its code. */
    /* thrashport (after kawkaw): Old palette-copy retries (ctr_renderer_palette_retry.inc). */
    *(.rodata.late.thrashport)
    /* layerfix (last): layer Draw mutation helpers (runner.c, vm_builtins.c). */
    *(.rodata.late.layerfix)
    /* argtower (after layerfix): Old-model Flowery tower faces (ctr_renderer.c, main.c). */
    *(.rodata.late.perfflowery)
    /* argcrash (after nativemac): friendly crash screen and release-quiet logging (z_argcrash.c). */
    *(.rodata.late.argcrash)
    /* engfix (after argcrash): game_end closes the game (main.c) and the spare-texture GPU wait (ctr_renderer.c, ctr_gpu_queue.c). */
    *(.rodata.late.engfix)
    *(.rodata.late.coverage.rooms)
    /* roomload: none here (its constants are in late text, .rodata.roomload_in_text). */
    *(.rodata.late.exportclean)
    *(.rodata.late.flowergpu)

    *(.rodata.late.benchfid)
    *(.rodata.late.inputlate)
    *(.rodata.late.pacer)
    /* oomport (after pacer): checked optional renderer/history arrays. */
    *(.rodata.late.oomport)
    *(SORT_BY_NAME(EXCLUDE_FILE (*z_bottomframe*.o *z_bottompaint.o *z_boxcache.o *ctr_log.o *z_rosabl.o *z_dimlight.o *z_upd1_options.o *z_upd1_audio.o *z_upd1_text.o *z_saveaudit_format.o *z_saveaudit_scan.o *z_thinart.o *z_dlghold.o *z_redpix.o *ctr_legal.o *z_utwindow.o *z_asrtext* *z_adpcm* *ctr_adpcm_probe.o *ctr_audio_system.o *z_knightnew_history.o *z_flowcode.o *ctr_flowervramg_promotion.o *ctr_flowervramg_palette.o *z_gogut* *z_builderx_new* *z_builderx_receipt* *z_sdlat* *ctr_input.o *ctr_fpsbox.o) .rodata.late.*))
    *(.rodata.late.builderxnew)
    *(.rodata.late.builderxreceipt)
    *(.rodata.late.gogut)
    *(.rodata.late.sdlat) *z_sdlat*(.rodata .rodata.*)
    /* gamedir (last; both games but DELTARUNE Old 3DS, where they stay in late text):
       z_gamedir.c's constants. */
    *(.rodata_gamedir2_late)
    /* credfix: the missing-file notice's names and text. */
    *(.rodata.credfix_late)
    *(.rodata.late.flowervramg_palette)
    *(.rodata.late.flowervramg_promotion)
    /* flowfull code paging (DELTARUNE New flowcode=lazy builds only, default Off, so no
       release build has these sections): z_flowcode.c. z_flowcode.o is out of the catch-all above. */
    *(.rodata.late.flowfullcode)

    *(.rodata.late.adpcm)
    /* snap names (last; both games): the L+SELECT scan prefix "snap_"
       (ctr_screenshot_path.c). Named outside .rodata.late.* so the catch-all above leaves it here. */
    *(.rodata.snapname_late)
    /* knightgpu: log formats, profile builds only (ctr_renderer.c's end). Named outside
       .rodata.late.* so the catch-all above leaves them here. */
    *(.rodata.knightgpu_late)
    /* freebytes: on UNDERTALE Old 3DS only, CMakeLists.txt takes these constants out of the late
       text block (argcrash's and pacer_io's lines and ctr_bench_io.o's catch-all) and puts them here: late code is
       the scarce reserve there, and its late constants page had 3.6 KB spare. Every other target keeps them in late
       text. */
    /* FREEBYTES_RODATA */
    /* utbugs4: virtual window position and final picture translation. */
    *(.rodata.utbugs4_late) *z_utwindow.o(.rodata .rodata.*)
    /* relprep: ctr_legal.o's constants, last (moved from relprep's place above): their size follows the release
       source URL, so a URL change moves no other constant. */
    KEEP(*ctr_legal.o(.rodata.late.relprep))
    *(.rodata.late.loadaudio)
    /* exitpanic argbind (DELTARUNE only): the five argui asset names (z_argbind.c). Named outside
       .rodata.late.* so the catch-all above leaves them here. */
    *(.rodata.argbind_late)
    /* knightgpu (DELTARUNE New only): log formats, profile builds only (ctr_renderer.c's end). */
    *(.rodata.knightgpu_compact_late)
    /* flowerhw (after knightgpu; DELTARUNE New only): the tower cuts' log strings
       (vine_new_retain.inc). Here, not in late text, so nothing follows the ld veneer there. */
    *(.rodata.flowerhw_late)
    /* knightgpu SY (after flowerhw D'+E, before flowerhw tshare): its log format, profile builds only
       (ctr_renderer.c's end). */
    *(.rodata.knightgpu_sy_late)
    /* knightgpu FC (after SY, before flowerhw tshare): its log format, profile builds only (ctr_renderer.c's end). */
    *(.rodata.knightgpu_fc_late)
    /* flowerhw tshare (DELTARUNE New only): its three log formats (vine_new_retain.inc's end). */
    *(.rodata.tshare_late)
    /* racefix: the save writer's retry log line (ctr_file_system.c's end). */
    *(.rodata.racefix_late)
    /* redpix: fingerprints and atlas positions of the two UT heads, Steam and GOG. */
    *z_redpix.o(.rodata.late.redpix)
    /* dlghold (last): names only, resolved at chapter initialization. */
    *(.rodata.late.dlghold)
    /* knightgpu FC (after tshare, so every late constant before keeps its address; DELTARUNE New
       only): its log formats and give-up reasons (ctr_renderer.c's end). */
    *(.rodata.knightgpu_fc2_late)
    /* GPU kick (last, after knightgpu FC; DELTARUNE New only, empty
       elsewhere): its log formats. Every earlier late constant keeps its address. */
    *(.rodata.cheaplevers_kick_late)
    /* sharebuf (last, after the GPU kick; DELTARUNE New only): its log formats and the
       list's path. Every earlier late constant keeps its address. */
    *(.rodata.sharebuf_late)
    /* drhitbox (last, after sharebuf; DELTARUNE only). */
    *z_drhitbox.o(.rodata .rodata.*)
    /* sharebuf G2 (last, after drhitbox; DELTARUNE New only): its log formats and the
       addresses of the G1 functions it calls. */
    *(.rodata.sharebuf_g2_late)
    /* KM (pacer part, last, after sharebuf; DELTARUNE New only): its bench-end totals and
       trace formats (the two it shares with the earlier KM part stay in that part's place). Every earlier late constant
       keeps its address. */
    *(.rodata.pacer_km5_late)
    /* utfade (last, after KM; UNDERTALE only): the two object names (z_utfade.c), then its other
       constants (none expected). */
    *(.rodata.utfade_late)
    *z_utfade.o(.rodata .rodata.*)
    /* datarefuse (last, after KM; UNDERTALE only): its two constants, the
       read-error stop's message and the mismatch stop's never-read placeholder (z_datarefuse.c). Every earlier late
       constant keeps its address. */
    *(.rodata.datarefuse_late)
    /* datarefuse warn: the warning's text and the UNSUPPORTED line's format. */
    *(.rodata.datarefuse_warn)
    *z_datarefuse.o(.rodata .rodata.*)
    /* thinart r4: reviewed private EX-entry artwork, appended after landing inputs. */
    *(.rodata.late.thinart)
    *(.rodata.utcredepi_late)
    *z_saveaudit_format.o(.rodata .rodata.*)
    *z_saveaudit_scan.o(.rodata .rodata.*)
    *(.rodata.late.audpar)
    /* upd1-s7: pending-settings path, after S7 constants. */
    *(.rodata.late.upd1)
    /* fightpix (UT only): guarded source fingerprints, no artwork. */
    *(.rodata.fightpix_late)
    *(.rodata.late.handover)
    *(.rodata.late.paintchg)
    *(.rodata.paintchg_idle_late)
    *(.rodata.late.noticescroll_pack)
    *(.rodata.late.fpsghost)
    *(.rodata_sfxlate)
    *(.rodata_sfxboost)
    *(.rodata_reclaim_menutime)
    /* btchoice's names, DELTARUNE only (UT_COLD_RODATA: UNDERTALE uses .aacout.rodata.btchoice); append only. */
    *(.rodata_btchoice)
    *(.rodata_undlg_speech)
    *(.rodata_opt3ds)
    /* bstall: unused DR selector; UT constants use AAC rodata. */
    *(.rodata_bstall)
    *(.rodata.late.audhandle)
    *(.rodata_splitall_steered)
    *(.rodata_magicrow)
    *(.rodata_dropin)
    /* PLAY_RODATA_INPUTS */
    *(.rodata_dlghome)
    /* omegahold: the bench scope index's no-memory line (bench_script.c); appended, so no late constant moves. */
    *(.rodata_omegahold)
    __late_rodata_end = ABSOLUTE(.);
  }
  /* 8 KiB (at first 4 KiB): late code's constants are mostly log formats; heapfrag's are 472 B, and
     screens' 3.4 KB had to go into late text instead. UNDERTALE n3DS had 1.2 KB left. */
  /* CMake substitutes 0x4000 in its build-local copy for profile/reachgate only, and 0x3000 for UNDERTALE Old 3DS
     (45 B were left). Growing this moves .data and .bss by whole pages
     only: check_layout.py --expect-shift verifies section-uniform OBJECT page moves; inspect remaining
     failures (including TLS separately) and require tools/analysis/shiftproof.py PROVEN. */
  __late_rodata_limit = ALIGN(__late_rodata_start, 0x1000) + /* TEST_RODATA_RESERVE */ 0x2000;
  .late.rodata.reserve :
  {
    BYTE(0);
    . += __late_rodata_end < __late_rodata_limit ? __late_rodata_limit - __late_rodata_end - 1 : 0;
  }
  ASSERT(__late_rodata_end < __late_rodata_limit,
         "late constants (.rodata.late.*) outgrew their reserve: see platform/3ds/late_reserve.ld")
}
INSERT AFTER .ARM.exidx;

SECTIONS
{
  /* ===== Writable data: after .data and the linker's .got, exactly 4 KiB, so .tdata, the init arrays and .bss
     move by whole pages only. ===== */
  .late.data . :
  {
    __late_data_start = ABSOLUTE(.);
    /* Features (append only): */
    *(.data.late.benchromfs)
    *(.data.late.relprep)
    /* RELPREP_ROMFS_data */
    /* Not listed yet: */
    /* screens (after relprep): after every late input already linked, so that none of those moves. */
    *(.data.late.screens)
    /* contention (after tpaggrow): the Old models' tile copies in VRAM. */
    *(.data.late.contention)
    /* knfuse (after texcache): Native fusion. */
    *(.data.late.knfuse)
    /* o3titan8 (after coverage): reserved for its opt-in phase layout; empty in default builds. */
    *(.data.late.o3titan8)
    /* lockfix (after o3titan8): empty selectors (main's titanthrash 210e822d carries the fix). */
    *(.data.late.lockfix)
    /* typed3 (after lockfix): typed AOT helpers and binding validation. */
    *(.data.late.typed3)
    /* exithang (after pixfix D): bounded exit, deadline and exit log (ctr_exit.c, ctr_exit_log.c). */
    *(.data.late.exithang)
    /* ringstart (after exithang): contention's command ring start reuse and run-on (ctr_gpu_queue.c). */
    *(.data.late.ringstart)
    /* argui (after ringstart): its data. */
    *(.data.late.argui)
    /* exithang follow-up (after argui): bounded diagnostic file delivery's data. */
    *(.data.late.exithang.files)
    /* thrashport (after kawkaw): Old palette-copy retries (ctr_renderer_palette_retry.inc). */
    *(.data.late.thrashport)
    /* layerfix (last): layer Draw mutation helpers (runner.c, vm_builtins.c). */
    *(.data.late.layerfix)
    /* argtower (after layerfix): Old-model Flowery tower faces (ctr_renderer.c, main.c). */
    *(.data.late.perfflowery)
    /* argcrash (after nativemac): friendly crash screen and release-quiet logging (z_argcrash.c). */
    *(.data.late.argcrash)
    /* engfix (after argcrash): game_end closes the game (main.c) and the spare-texture GPU wait (ctr_renderer.c, ctr_gpu_queue.c). */
    *(.data.late.engfix)

    *(.data.late.benchfid)
    *(.data.late.inputlate)
    *(.data.late.pacer)
    *(.data.late.pacer_io)
    *(.data.late.pacer_vc)
    /* utold lava: its data. */
    *(.data.late.utlava)
    *(SORT_BY_NAME(EXCLUDE_FILE (*z_bottomframe*.o *z_bottompaint.o *z_boxcache.o *ctr_rosalina.o *z_hitcheck.o *z_rosabl.o *z_dimlight.o *z_upd1_options.o *z_upd1_audio.o *z_upd1_text.o *z_thinart.o *z_labcut.o *ctr_fpsbox.o *z_utwindow.o *z_asrtext* *z_adpcm* *ctr_adpcm_probe.o *ctr_audio_system.o *z_knightnew_history.o *z_flowcode.o *z_gogut* *z_builderx_new* *z_builderx_old* *z_loadscreen.o *ctr_benchmark.o *z_sdlat* *ctr_legal.o) .data.late.*))
    *(.data.late.builderxnew)
    *(.data.late.builderxold)
    *(.data.late.builderxoldconst)
    /* utoldloop: append copied local caches here, never in ordinary BSS. */
    *aot_utold_*.o(.data .data.* .bss .bss.* COMMON)
    /* pacer RAM spool: the spool's pointer, then any other late data of ctr_benchmark.c,
       which is out of the catch-all above. */
    *(.data.late.pacer_rows)
    *ctr_benchmark.o(SORT_BY_NAME(.data.late.*))
    *(.data.late.gogut)
    *(.data.late.sdlat) *z_sdlat*(.data .data.*)
    /* builderx chapter setup: its progress state. */
    *(.data.late.builderxhash)
    /* credfix: any initialised data of UNDERTALE's text lookup front (none expected). */
    *aot_gettext.o(.data .data.*)
    /* flowfull code paging (DELTARUNE New flowcode=lazy builds only, default Off, so no
       release build has these sections): z_flowcode.c. z_flowcode.o is out of the catch-all above. */
    *(.data.late.flowfullcode)
    /* knightnew (DELTARUNE New only, empty elsewhere): z_knightnew_history.c and
       ctr_renderer.c's KnightHistory_layout table. z_knightnew_history.o is out of the catch-all above. */
    *(.data.late.knightnew)
    /* benchfix (both games): the sweep start's chapter-1 data.win answer (ctr_benchmark.c's end,
       the _stat_r wrap). Named outside .data.late.* so ctr_benchmark.o's line above leaves it here. */
    *(.data.benchfix_late)
    /* benchfix (after the block above; both games): the window line budget's state. */
    *(.data.benchfix_lines_late)
    /* benchfix (both games): the held lines' window boundary snapshot. */
    *(.data.benchfix_r6_late)

    *(.data.late.adpcm)
    /* freebytes: on UNDERTALE Old 3DS only, CMakeLists.txt takes ctr_screens.c's settings
       strings out of the late text block and puts them here: late code is the scarce reserve there, and this page
       had 3.3 KB spare. Read only, never written. Every other target keeps them in late text. */
    /* FREEBYTES_DATA */
    /* utbugs4: virtual window position and final picture translation. */
    *(.data.late.utbugs4)
    /* fpsbox75zm: DELTARUNE painter/cache lifetime lock, after existing data. */
    *(.data.fpsbox75zm_late)
    /* GPU kick (last, after fpsbox; DELTARUNE New only, empty elsewhere;
       it has no data today). */
    *(.data.cheaplevers_kick_late)
    /* drhitbox (last, after the GPU kick; DELTARUNE only). */
    *z_drhitbox.o(.data .data.*)
    /* KM rev 5 (last, after drhitbox; DELTARUNE New only; it has no data today). */
    *(.data.pacer_km5_late)
    /* pacer (UNDERTALE Old only): the codebook share's lock and slots. */
    *(.pacer_share_data)
    /* thinart r4: reviewed private EX-entry artwork, appended after landing inputs. */
    *(.data.late.thinart)
    /* pacer (after thinart; UNDERTALE Old only): the audio arena's lock, lists and counters. */
    *(.pacer_arena_data)
    *(.data.utcredepi_late)
    /* drawbatch: zeroed draw counters in the paid data reserve, after all existing data. */
    *(.data.drawbatch_late)
    /* errtext E1: explicit zero-initialised mutable state in the paid reserve;
       no new BSS, preserving Old's heap page boundary. */
    *(.data_errtext_e1)
    *z_errtext_e1.o(.data .data.*)
    /* bonepulse: the three bone objects'
       indices, found once (ctr_renderer.c's end). */
    *(.data.bonepulse_late)
    /* battlesplit: its state (a pointer and a few flags, explicitly initialised), after E1's; no BSS. */
    *(.data_battlesplit)
    *z_battlesplit.o(.data .data.*)
    /* battletouch: its state, explicitly initialised in the paid data reserve (no new BSS, as errtext E1). */
    *(.data_battletouch)
    *z_battletouch.o(.data .data.*)
    /* menutime (UNDERTALE only, empty in DELTARUNE): z_menutime.c's state, explicit
       zeroes in this paid reserve (new late statics would move the Old 3DS's __end__ over a page). */
    *(.data.menutime_late)
    /* heldslow (UNDERTALE only): one pointer to its heap state, 4 bytes. */
    *(.data.heldslow_late)
    /* fightpix (after scanout's heldslow; UT only): cached epoch bias, refreshed on exact-mode changes. */
    *(.data.fightpix_late)
    *(.data.late.dimlight)
    /* hplcopy and seamlocal keep no late data: their state is on the heap. */
    /* layout (after bonepulse; UNDERTALE only): its 8-byte root (explicitly initialised;
       no BSS). */
    *(.data_layout)
    *z_layout.o(.data .data.*)
    /* layout's appended data: lyRoot2, the state added after lyRoot
       (z_layout.c's .data_layout2; outside .data.*, so the line above doesn't take it). Last, so nothing moves. */
    *(.data_layout2)
    *(.data.late.bottomframe)
    /* bottomflip (after layout; UNDERTALE only): one pointer to its heap state,
       4 bytes. */
    *(.data.bottomflip_late)
    /* noticescroll: 60 B document metadata; heap blocks exist only while Legal is open. */
    *(.data.late.noticescroll)
    *(.data_dlgflash)
    /* letterdraw glyph-pair memo (UNDERTALE Old only): one pointer to its heap block, 4 bytes. */
    *(.data_letterdraw_memo)
    /* letterdraw plan variants (UNDERTALE Old only): one pointer to its heap block, 4 bytes. */
    *(.data_letterdraw_plan)
    /* smoothold (UNDERTALE only): the wrappers' table (eight words naming the functions they
       call) and two flag bytes, 36 B, explicitly initialised (ctr_renderer.c's end, from utwindow_compile.py's
       helper pass). Last, so nothing moves. */
    *(.data_smoothold)
    *(.data_storyhitch)
    *(.data_utfix1130)
    *(.data_utfix2)
    __late_data_end = ABSOLUTE(.);
  }
  /* LATE_DATA_RESERVE: 0x1000, or 0x2000 in UNDERTALE Old draw path lab builds (CMakeLists.txt, s12). */
  __late_data_limit = __late_data_start + /* LATE_DATA_RESERVE */ 0x1000;
  .late.data.reserve :
  {
    BYTE(0);
    . += __late_data_end < __late_data_limit ? __late_data_limit - __late_data_end - 1 : 0;
  }
  ASSERT(__late_data_end < __late_data_limit,
         "late data (.data.late.*) outgrew its reserve: see platform/3ds/late_reserve.ld")
}
INSERT BEFORE .tdata;

SECTIONS
{
  /* ===== Zero-initialised statics: after .bss, where growth moves nothing (only __end__). ===== */
  /* Not NOLOAD: that would leave it outside the data segment, where the loader maps nothing. Its inputs are NOBITS,
     so it takes no file space. */
  .late.bss . :
  {
    /* Features (append only): */
    *(.bss.late.benchromfs)
    *(.bss.late.relprep)
    /* RELPREP_ROMFS_bss */
    *(.bss.late.loadtime)
    *(.bss.late.colflip)
    /* argcheck (UT late-text reclaim): collision_compat.c's statics' place in UNDERTALE (collision_gm14.c). */
    KEEP(*(.bss.late.colflipgap))
    *(.bss.late.heapfrag)
    /* Not listed yet: */
    *(.bss.late.utpolish)
    /* screens (after relprep): after every late input already linked, so that none of those moves. */
    *(.bss.late.screens)
    /* colflip: collision_gm14.c's statics, last. */
    *(.bss.late.colflip_gm14)
    /* benchromfs (after colflip_gm14): the pre-window observer, after every late input already linked. */
    *(.bss.late.benchromfs.prewindow)
    /* noports: its late statics (lateNameCache), named so that later features' statics go after them. */
    *(.bss.late.noports3)
    /* contention (after tpaggrow): the Old models' tile copies in VRAM. */
    *(.bss.late.contention)
    /* texcache (after contention): packed-copy value ranking. */
    *(.bss.late.texcache)
    /* knfuse (after texcache): Native fusion. */
    *(.bss.late.knfuse)
    /* coverage (after knfuse): the RomFS bench supplement and the state dump's name helper. */
    *(.bss.late.coverage)
    /* o3titan8 (after coverage): reserved for its opt-in phase layout; empty in default builds. */
    *(.bss.late.o3titan8)
    /* lockfix (after o3titan8): empty selectors (main's titanthrash 210e822d carries the fix). */
    *(.bss.late.lockfix)
    /* typed3 (after lockfix): typed AOT helpers and binding validation. */
    *(.bss.late.typed3)
    /* uthud (pixfix A, after alarm14; utgrid reverted): view_snap, UNDERTALE only. */
    *(.bss.late.uthud)
    /* pixfix (task D, DELTARUNE only): after uthud, so that none of those moves. */
    *(.bss.late.pixfix)
    /* exithang (after pixfix D): bounded exit, deadline and exit log (ctr_exit.c, ctr_exit_log.c). */
    *(.bss.late.exithang)
    /* colline (colflip follow-up check, slim; after exithang): colline_gm14.c's statics, last. */
    *(.bss.late.colline_gm14)
    /* menupause (after colline): its statics. */
    *(.bss.late.menupause)
    /* ringstart (after menupause): contention's command ring start reuse and run-on (ctr_gpu_queue.c). */
    *(.bss.late.ringstart)
    /* pixgrid (pixfix task F, UNDERTALE only; after ringstart), so that none of those moves. */
    *(.bss.late.pixgrid)
    /* btnprompt (after pixgrid): the glyphs as read and the prompts' strings. */
    *(.bss.late.btnprompt)
    /* argui (after btnprompt): its statics. */
    *(.bss.late.argui)
    /* exithang follow-up (after argui): bounded diagnostic file delivery's statics. */
    *(.bss.late.exithang.files)
    /* pixpress (pixfix task E, DELTARUNE only): at the end of the list, so that none of those moves. */
    *(.bss.late.pixpress)
    /* pixnslice (pixfix task C, DELTARUNE only): after pixpress, so that none of those moves. */
    *(.bss.late.pixnslice)
    /* utaudio (after pixnslice): ctr_audio_system.c's late statics. */
    *(.bss.late.utaudio)
    /* thrashport (after kawkaw): Old palette-copy retries (ctr_renderer_palette_retry.inc). */
    *(.bss.late.thrashport)
    *(.bss.late.exithang.midfile)
    /* layerfix (last): layer Draw mutation helpers (runner.c, vm_builtins.c). */
    *(.bss.late.layerfix)
    /* argtower (after layerfix): Old-model Flowery tower faces (ctr_renderer.c, main.c). */
    *(.bss.late.perfflowery)
    /* vramtouch (after argtower): whether this is Azahar. */
    *(.bss.late.vramtouch)
    /* argcrash (after nativemac): friendly crash screen and release-quiet logging (z_argcrash.c). */
    *(.bss.late.argcrash)
    /* engfix (after argcrash): game_end closes the game (main.c) and the spare-texture GPU wait (ctr_renderer.c, ctr_gpu_queue.c). */
    *(.bss.late.engfix)
    /* optmenu (after engfix): the options menu's statics. */
    *(.bss.late.optmenu)
    *(.bss.late.coverage.rooms)
    /* pillar (after coverage): the exact fountain mesh's statics, DELTARUNE only. */
    *(.bss.late.pillar)
    /* loadscreen (after pillar): its state. */
    *(.bss.late.loadscreen)
    /* roomplan (after loadscreen): the room plan's statics. */
    *(.bss.late.roomplan)
    /* roomload (after engfix item 6): the room change finishes the room's code and tile reads (z_roomload.c,
       ctr_textures.c's tail). */
    *(.bss.late.roomload)
    /* cmdlabel (after roomload; DELTARUNE only). */
    *(.bss.late.cmdlabel)
    /* o2crash (after cmdlabel): the lab guard's sleep, parked when the heap is gone (ctr_lab.c). */
    *(.bss.late.o2crash)
    /* boxedge (after o2crash): the drawSprite it calls (ctr_boxedge.c). */
    *(.bss.late.boxedge)
    /* dogcheck (after boxedge; DELTARUNE only): what the rope and dog covered in each buffer. */
    *(.bss.late.dogcheck)
    /* cmdlabel smartmix (after dogcheck): its switch and marks, apart so .bss.late.cmdlabel keeps its size. */
    *(.bss.late.cmdlabel.mix)
    /* drold (after dogcheck's lines): escape elision's point_direction results (vm_aot_escape.c). */
    *(.bss.late.drold)
    /* natsurf6 (after drold): native-scale game surfaces beyond the application surface's size (ctr_natsurf6.c). */
    *(.bss.late.natsurf6)
    /* asgdraw (after natsurf6): the held run's state. */
    *(.bss.late.asgdraw)
    /* flowergpu (after asgdraw). */
    *(.bss.late.flowergpu)
    /* bggrid (after flowergpu; DELTARUNE only). */
    *(.bss.late.bggrid)
    /* utstall (after bggrid). */
    *(.bss.late.utstall)
    /* panelgrid (cmdlabel, after utstall; DELTARUNE only). */
    *(.bss.late.panelgrid)
    /* benchfid (after panelgrid). */
    *(.bss.late.benchfid)
    *(.bss.late.benchfid.hidden)
    /* crispart (after benchfid; DELTARUNE only). */
    *(.bss.late.crispart)
    *(.bss.late.inputlate)
    /* smalltext (after inputlate; UNDERTALE only): Crisp small text's state (z_smalltext.c). */
    *(.bss.late.smalltext)
    *z_smalltext.o(.bss .bss.* COMMON)
    *(.bss.late.pacer)
    /* oomport (after pacer): checked optional renderer/history arrays. */
    *(.bss.late.oomport)
    /* utflowey (after oomport). */
    *(.bss.late.utflowey)
    /* utflowey iteration 3: z_utflowey.c's sin/cos table. */
    *(.bss.late.utflowey3)
    /* krsharp (after utflowey). */
    *(.bss.late.krsharp)
    /* utsfx (after krsharp; UNDERTALE only): the sound plan's statics. */
    *(.bss.late.utsfx)
    /* utflames heat shimmer: the shimmer script's code entry and variables. */
    *(.bss.late.utflames)
    /* utkill: the plain sprite draw's kept tile part; utdust: the destroyed-instance batch,
       its set and the last gravity direction's pair. */
    *(.bss.late.utkill)
    *(.bss.late.utdust)
    /* utkill vapor (after utdust): the monster dust's last data string and its length (z_utkill_vapor.c). */
    *(.bss.late.utkill.vapor)
    /* utkill swarm (after utkill vapor): the swarm, its state and counters (z_utkill_swarm.c). */
    *(.bss.late.utswarm)
    *z_utkill_swarm*(.bss .bss.* COMMON)
    /* bootlog (after utkill swarm, before the catch-all): its state, and shots builds' boot capture. */
    *(.bss.late.bootlog)
    /* utasgore (after bootlog, before the catch-all): the steady path's plan cache (utaKeys). */
    *(.bss.late.utasgore)
    *(SORT_BY_NAME(EXCLUDE_FILE (*z_bottomframe*.o *z_bottompaint.o *z_boxcache.o *z_rosabl.o *z_dimlight.o *z_upd1_options.o *z_upd1_audio.o *z_upd1_text.o *z_thinart.o *z_labcut.o *ctr_fpsbox.o *z_utwindow.o *z_asrtext* *z_adpcm* *ctr_adpcm_probe.o *ctr_audio_system.o *z_knightnew_history.o *z_flowcode.o *z_gogut* *z_loadscreen.o *z_symverdict* *z_smalltext_dr* *z_utstall* *z_sdmigrate* *libswkbd_late.a:* *ctr_renderer.o *z_itemverdict.o *z_phaseplan* *z_sdlat* *z_gamedir* *ctr_flowervramg_palette.o *z_saveaudit_format.o *z_shopsplit.o) .bss.late.*))
    /* packscreen (after the catch-all): the setup line it draws. */
    *(.bss.late.packscreen)
    /* symverdict (after packscreen; UNDERTALE only): the table's bits. */
    *(.bss.late.symverdict)
    *z_symverdict.o(.bss .bss.* COMMON)
    /* utstall (after symverdict): the plan scene's code ids. */
    *(.bss.late.utstall7)
    /* sdmigrate (after utstall item 7; both games): the chapter check's state, then the placeholder that keeps the
       retired folder move's buffers' bytes (z_sdmigrate.c), so nothing after it moves. Both KEEP'd: UNDERTALE never
       reads the state and nothing reads the placeholder, and --gc-sections would drop them. The block's two ends
       are marked for the size assert beside the late code one (above). */
    __sdmigrate_block_start = ALIGN(4);
    KEEP(*(.bss.late.sdmigrate))
    /* bonegate (dv8; UT release, diagnostics excluded): its 8 B state, carved from the placeholder below (smSpare is
       8 B shorter under the same condition, z_sdmigrate.c SM_CARVE_BONEGATE), so the block and every later address stay.
       After hf (4-aligned, 12 B) and before smSpare (1-aligned), so no padding is added. */
    KEEP(*(.bss.bonegate_late))
    /* paintchg (after bonegate): one heap root each, 4 B, carved the same way (z_sdmigrate.c
       SM_CARVE_BOXCACHE, UT Old only; SM_CARVE_BOTTOMPAINT, UT); all mutable cache payload is allocated. Both
       objects are out of the catch-all above. 4-aligned and before smSpare, so no padding is added. */
    KEEP(*(.bss.late.paintchg))
    KEEP(*(.bss.late.paintchg_idle))
    /* msglock (UT): the drain's thread, its lost count and its overflow, 16 B, carved the same way
       (z_sdmigrate.c SM_CARVE_MSGLOCK). 4-aligned and before smSpare, so no padding is added. */
    KEEP(*(.bss.msglock_late))
    /* soulahead (UT with Tremor): ctr_soulahead.inc's 48 B, carved the same way, last (z_sdmigrate.c
       SM_CARVE_SOULAHEAD also holds the 8-alignment pad before it), so no tenant above moves. */
    KEEP(*(.bss.soulahead_late))
    /* samestart (UT): ctr_samestart.inc's 292 B state, carved the same way after soulahead
       (z_sdmigrate.c SM_CARVE_SAMESTART; 4-aligned after soulahead's 8-aligned end, so no pad). */
    KEEP(*(.bss.samestart_late))
    /* framelead (UT Old): ctr_frame_pacer.c's 100 B of state, carved the same way after
       samestart (z_sdmigrate.c SM_CARVE_FRAMELEAD; 4-aligned after samestart's 4-aligned end, so no pad).
       Named outside .bss.late.*, so the sorted
       catch-all above leaves it here. */
    KEEP(*(.bss_framelead_late))
    /* savewarn (UT): z_savewarn.c's 56 B of state, carved the same way after framelead (Old) or
       samestart (New) (z_sdmigrate.c SM_CARVE_SAVEWARN; 4-aligned after a 4-aligned end, so no pad). */
    KEEP(*(.bss_savewarn_late))
    /* gameclock (both games): z_gameclock.c's 112 B of state, carved the same way last (z_sdmigrate.c
       SM_CARVE_GAMECLOCK; 4-aligned after a 4-aligned end, so no pad). */
    KEEP(*(.bss_gameclock_late))
    KEEP(*z_sdmigrate.o(.bss.sdmigrate_spare))
    __sdmigrate_block_end = .;
    *z_sdmigrate.o(.bss .bss.* COMMON)
    /* swkbd (after sdmigrate; UNDERTALE only): the essay keyboard's state, then libctru's
       keyboard applet's. */
    *(.bss.late.swkbd)
    *libswkbd_late.a:*(.bss .bss.* COMMON)
    *libctru.a:swkbd.o(.bss .bss.* COMMON)
    /* symverdict on DELTARUNE New: the table's bits (z_symverdict_dr.c). */
    *(.bss.late.symverdict_dr)
    *z_symverdict_dr.o(.bss .bss.* COMMON)
    /* smartcut: the item table's last load and the direct tile path's test-build
       counters. Then any other late statics of ctr_renderer.c and z_itemverdict.c, both out of the catch-all above. */
    *(.bss.late.smartcut)
    *ctr_renderer.o(SORT_BY_NAME(.bss.late.*))
    *z_itemverdict.o(SORT_BY_NAME(.bss.late.*))
    /* rosalina2 (after smartcut): the Rosalina watcher's statics (ctr_rosalina.c). */
    *(.bss.rosalina2_late)
    *ctr_rosalina.o(.bss .bss.* COMMON)
    /* utflames native answers (after rosalina2; UNDERTALE only): collision_circle's kept box (z_utflames.c). */
    *(.bss.utfnative_late)
    /* utflames helix (after the native answers; UNDERTALE only): the sine shape's soul box and sine memo. */
    *(.bss.utfhelix_late)
    /* utflowey (after utflames helix; UNDERTALE only): the cut scene's aged tiles and their
       real frames. */
    *(.bss.late.utflpin)
    /* phaseplan (DELTARUNE only, last, after utflpin): the current room's phases (z_phaseplan.c). */
    *(.bss.late.phaseplan)
    *z_phaseplan.o(.bss .bss.* COMMON)
    *(.bss.late.gogut)
    *(.bss.late.sdlat) *z_sdlat*(.bss .bss.* COMMON)
    /* benchshown: the presentation v1 counts per room visit (named outside .bss.late.*, so that
       the catch-all above leaves them here). */
    *(.bss.benchshown_late)
    /* utstall (both games): the reader's game cache pointer (ctr_textures.c).
       Named outside .bss.late.* so the sorted catch-all above leaves it here. */
    *(.bss.utstall8_late)
    /* utstall item 8 step 1c (both games): the complete marker's last answer (ctr_texture_pack.c). */
    *(.bss.utstall8c_late)
    /* utflowey packed tier (after utstall; UNDERTALE Old only): each page's SD reads. */
    *(.bss.late.utflpk)
    /* drresid (DELTARUNE New): its state (z_drresid.c). */
    *(.bss.drresid_late)
    *z_drresid.o(.bss .bss.* COMMON)
    /* utold partial sprites (both games): the partial-tile path's tile cache. Named outside
       .bss.late.* so ctr_renderer.o's own late line above leaves it here. */
    *(.bss.utpart_late)
    /* utflowey turned culls (before flowhalf; UNDERTALE only): the kept pre-cull state. */
    *(.bss.utfldraw_late)
    /* flowhalf (last, halfart and halfcensus builds only): the patch's state and the census's counters. */
    *(.bss.flowhalf_late)
    /* spikerec (playtest builds only; named outside .bss.late.*): the spike ring (8 KiB) and its state (z_spikerec.c). */
    *(.bss.spikerec_late)
    *z_spikerec.o(.bss .bss.* COMMON)
    /* soulshake (UNDERTALE only): the view follower's state. */
    *(.bss.soulshake_late)
    /* gamedir (after soulshake): the layer's state (z_gamedir.c). */
    *(.bss.late.gamedir)
    *z_gamedir.o(.bss .bss.* COMMON)
    /* gamedir2's menu sounds' state (ctr_audio_system.c), named outside .bss.late.*. */
    *(.bss.gamedir2_late)
    /* legalui (after soulshake): the Legal notices and Credits pages' state (ctr_legal.c's end). */
    *(.bss.legalui_late)
    /* smalltext on DELTARUNE New: Crisp small text's state (z_smalltext_dr.c). */
    *(.bss.late.smalltext_dr)
    *z_smalltext_dr.o(.bss .bss.* COMMON)
    /* bubbleclip (after soulshake; UNDERTALE only): the writer's variable ids, the bubble table and the writers' plans
       (z_smalltext.c's end).
       Named outside .bss.* so z_smalltext.o's line above leaves it here. */
    *(.bss_bubbleclip_late)
    /* credfix (after flowhalf): each voice's own gain. */
    *(.bss.credfix_late)
    /* credfix: any statics of UNDERTALE's text lookup front (aot_gettext.c; none expected). */
    *aot_gettext.o(.bss .bss.* COMMON)
    *(.bss.late.flowervramg_palette)
    /* flowfull code paging (DELTARUNE New flowcode=lazy builds only, default Off, so no
       release build has these sections): z_flowcode.c. z_flowcode.o is out of the catch-all above. */
    *(.bss.late.flowfullcode)
    /* knightnew (DELTARUNE New only, empty elsewhere): z_knightnew_history.c and
       ctr_renderer.c's KnightHistory_layout table. z_knightnew_history.o is out of the catch-all above. */
    *(.bss.late.knightnew)
    /* utflowey2 (UNDERTALE Old only): its state (z_utstall.c's end). */
    *(.bss.utfl2_late)
    . = __roomdraw_active ? ALIGN(4) : .;
    __roomdraw_cache_start = .;
    *(.bss.roomdraw_cache)
    . = __roomdraw_active ? __roomdraw_cache_start + 25 : .;
    /* leavekeep: the exit mark and the delayed crash test's state. */
    *(.bss.leavekeep_late)
    *z_leavekeep.o(.bss .bss.* COMMON)
    /* exittrail (exittrail builds only): the trail's line ring and state. */
    *(.bss.exittrail_late)
    *z_exittrail.o(.bss .bss.* COMMON)
    /* flowend (UNDERTALE only): the room's planned sounds kept from the shedding (ctr_audio_system.c's
       end). Named outside .bss.late.* so the catch-alls above leave it here. */
    *(.bss.flowend_late)
    /* repack (DELTARUNE New): its state (ctr_repack.inc). */
    *(.bss.repack_late)
    /* offkill (UNDERTALE only): the entries of romfs:/offkill.bin and their count
       (z_offkill.c). Named outside .bss.late.* so the catch-alls above leave it here. */
    *(.bss.offkill_late)
    *z_offkill.o(.bss .bss.* COMMON)
    /* flowend (UNDERTALE only): a background decode's loop-seam measure (ctr_audio_system.c).
       Its own section, so the statics in .bss.flowend_late keep their offsets from that section's anchor. */
    *(.bss.flowend_seam)
    /* freewins (both games): the stats block's last heap figures and its window count
       (main.c's end). Named outside .bss.late.* so the catch-all above leaves it here. */
    *(.bss.freewins_late)
    /* stallfix (both games): the held frames of the scene being measured (ctr_benchheld.inc). */
    *(.bss.stallfix_late)
    /* utorder (UNDERTALE only): the draw order key counter (z_utorder.c). */
    *(.bss.utorder_late)
    /* utgapfix (UNDERTALE only): the builtin string_char_at's walk falls back to (z_utflames.c's end). */
    *(.bss.utgapfix_late)
    /* Second room-bound entry cache slot, available for later bindings. */
    . = __roomdraw_active ? ALIGN(4) + 33 : .;
    /* writerfront (freebies, after textfront; UNDERTALE Old only): the front's lookups (z_writerfront.c). */
    *(.bss.writerfront_late)
    *z_writerfront.o(.bss .bss.* COMMON)
    /* freebies restart preload (UNDERTALE only): the plan, the restart and the last scene key
       (z_freebies.c). Named outside .bss.late.* so the catch-alls above leave it here. */
    *(.bss.freebies_late)
    *z_freebies.o(.bss .bss.* COMMON)
    /* freewins (UNDERTALE Old only): the texture cache and its busy flag
       (z_utstall_l2.c). */
    *(.bss.freewins_r4_late)
    /* freewins (UNDERTALE Old only): the two big ds_maps' storage parked between
       a VM reset and their first ds_map_add (vm_builtins.c's end, freewins_maps.h). */
    *(.bss.freewins_r5_late)

    /* flowpitch (last; both games): its log-once flag (ctr_audio_system.c's end). */
    *(.bss.flowpitch_late)
    *(.bss.late.adpcm)
    /* The PCM blocks waiting for their channel (ctr_audio_system.c's end). */
    *(.bss.pcmwait_late)
    /* benchfix (both games): the held boundary's room start and hidden-read flag
       (ctr_benchmark.c's end); DELTARUNE Old: the tour warm-up's last room (bfTourRoom). */
    *(.bss.benchfix_r7_late)
    /* frametrace (last; test builds only): its state, the open files' names and the
       dump's 4 KiB buffer (z_frametrace.c; the records themselves are allocated). */
    *(.bss.frametrace_late)
    *z_frametrace.o(.bss .bss.* COMMON)
    /* utold Continue transition: the original script code index. */
    *(.bss.utoldcontblack_late)
    /* knightgpu (DELTARUNE New only): the lending state (ctr_renderer.c's end). Named outside
       .bss.late.* so ctr_renderer.o's own late line above leaves it here. */
    *(.bss.knightgpu_late)
    /* utold c112dtm: the pending record's cache (4 B). */
    *(.bss.utolddtm_late)
    /* utext (UNDERTALE test builds only, empty in release): UTX_SHADOW's counters. */
    *(.bss.utext_late)
    /* usstop: the provoke test's read count (exit trail builds only). */
    *(.bss.usstop_late)
    /* asrtext: the optional glyph rule in the loaded pack. */
    *(.bss.late.asrtext)
    /* flowend burst: the step's play count and pending-voice bits (8 B, UNDERTALE only). */
    *(.bss.flowburst_late)
    /* usstop: the veto on the exit's heap frees (1 B, UNDERTALE only; its own
       section so the existing usstop statics keep their places). */
    *(.bss.usstop_veto)
    /* cdid (last; both games): the 16 cached entry indexes (64 B). */
    *(.bss.cdid_late)
    /* cdbox (last; UNDERTALE only): the box kept for the next three bbox reads. */
    *(.bss.cdbox_late)
    /* utbugs4: unmodified virtual window coordinates. */
    *(.bss.late.utbugs4)
    /* tbox: two bits of cursor verdict per font (16 B) and the fitted reach (16 B). */
    *(.bss.tbox_late)
    /* pacebot (last production statics): the GPU queue's VBlank1 callback, chained (4 B). */
    *(.bss.pacebot_late)
    /* flowpre (last; UNDERTALE only): the Omega Flowey phase song's spare decoder, its
       path and state (1,017 B); its own last section so every earlier late static keeps its address. */
    *(.bss.flowpre_late)
    /* flowstream (after flowpre; UNDERTALE Old only): the plan tiles seen resident,
       and the refill read. */
    *(.bss.flowstream_late)
    /* Keep the string binding's cache at its original offset in the reserved 41 B. */
    . = __strnum_active ? ALIGN(4) : .;
    . += __strnum_active ? 32 : 0;
    *(.bss.strnum_slot)
    . += __strnum_active ? 5 : 0;
    /* fpsbox (tail replacement, after flowstream and trailfront): main-thread display sampler
       (12 B). */
    *(.bss.late.fpsbox)
    /* exitpanic (both games): the loader's return address record (4 B, z_leavekeep.c's lkLoader).
       Named outside .bss.* so z_leavekeep.o's line above leaves it here. */
    *(.bss_exitpanic_late)
    . = __roommap_active ? ALIGN(4) : .;
    __roommap_cache_start = .;
    *(.bss.roommap_cache)
    . = __roommap_active ? __roommap_cache_start + 61 : .;
    /* evguard (after itemfront; UNDERTALE only): the current run's test (24 B). */
    *(.bss.evguard_late)
    /* flowhitch (after evguard; UNDERTALE only): the sounds the guard shed
       this room, their forms before, the spare decoders and first buffers; its own last section so every
       earlier late static keeps its address. */
    *(.bss.flowhitch_late)
    /* flowhitch (UNDERTALE only): its room and song marks. */
    *(.bss.flowhitch4_late)
    *(.bss.late.loadaudio) /* after every existing flowhitch static */
    /* postkick (after loadaudio; UNDERTALE only): the held runner (4 B). */
    *(.bss.postkick_late)
    /* utrect (after postkick; UNDERTALE only): the script's code index and its draw's
       function index (8 B). */
    *(.bss.utrect_late)
    /* uttc (after utrect; UNDERTALE only): the tile index's key and block pointer. */
    *(.bss.uttc_late)
    /* knightgpu d2 (DELTARUNE New only): the quads of a held pass kept to be made a tile at a time
       (ctr_renderer.c's end). Named outside .bss.late.* so ctr_renderer.o's own late line above leaves it here. */
    *(.bss.knightgpu_tiled_late)
    /* knightgpu O9 (after d2; DELTARUNE New only): the held calls (ctr_renderer.c's end). */
    *(.bss.knightgpu_lazy_late)
    /* knightgpu A (after O9; DELTARUNE New only): the compaction's block lists and plan (ctr_renderer.c's
       and ctr_memory.c's ends). */
    *(.bss.knightgpu_compact_late)
    /* creddodge presize (last, after knightgpu; UNDERTALE only): each object's last
       selfVars capacity (1 KiB, colline_gm14.c's end). */
    *(.bss.cdcap_late)
    /* benchcut (both games; bench only): the
       label shadows. */
    *(.bss.benchcut_late)
    /* textcase (after benchcut; UNDERTALE Old only): the table's header and
       pointer, its state and the direct-jump count (z_textcase.c). */
    *(.bss.codeclose_case_late)
    *z_textcase.o(.bss .bss.* COMMON)
    /* writerfirst (after textcase; UNDERTALE Old writerfront builds only): the Draw's
       code index, the wrapped function, the variables and the count (z_writerfirst.c). */
    *(.bss.codeclose_wf_late)
    *z_writerfirst.o(.bss .bss.* COMMON)
    /* utburst (after writerfirst; UNDERTALE only): the script checks and the held vines. */
    *(.bss.utburst_late)
    *z_utburst.o(.bss .bss.* COMMON)
    /* flowerhw (after utburst; DELTARUNE New only): the emit state and
       per-strip u table (vine_new_retain.inc); towerprof's counters in its test builds. */
    *(.bss.flowerhw_late)
    /* knightgpu FC (after flowerhw D'+E, before flowerhw tshare; DELTARUNE New only): its per-room state
       (ctr_renderer.c's end). */
    *(.bss.knightgpu_fc_late)
    /* flowerhw tshare (DELTARUNE New only): the wait's frame and counts (vine_new_retain.inc's end). */
    *(.bss.tshare_late)
    /* racefix: the lost save paths and their lock (ctr_file_system.c's end). */
    *(.bss.racefix_late)
    /* utring (last, after racefix; UNDERTALE Old only): instance_create's builtin and its data.win. */
    *(.bss.utring_late)
    *z_utring.o(.bss .bss.* COMMON)
    /* btlentry (after utring; UNDERTALE Old only): its object indices, room visit and reads in flight. */
    __btlentry_bss_start = .;
    *(.bss.btlentry_late)
    /* btlentry's bss slot: 520 B (r3 uses 100 B; r5 adds about 192 B), the same rule as its text slot. */
    __btlentry_bss_gap_start = ABSOLUTE(.);
    . = . > __btlentry_bss_start ? __btlentry_bss_start + 520 : .;
    __btlentry_bss_gap_end = ABSOLUTE(.);
    /* titandiag (titandiag builds only): the recorder's entry table and state. */
    *(.bss.titandiag_late)
    *z_titandiag.o(.bss .bss.* COMMON)
    /* titancpu L1 (DELTARUNE New only): the surfaces' sample stamps. */
    *(.bss.titancpu_late)
    /* pacerflush (both games): where the top consoles are (z_pacerflush.c). */
    *(.bss.pacerflush_late)
    /* fpsbox (after pacerflush): the counter state. */
    *(.bss.fpsbox75zm_late)
    /* Audio drone and load play-through (UNDERTALE only): the stream contexts'
       cached copies (ctr_audio_system.c's end), the load window's voice snapshot (ctr_loadaudio_mix.inc's end). */
    *(.bss.audofix_late)
    /* knightgpu FC (after tshare, so every late static before keeps its address; DELTARUNE New
       only): its list of copies, the block buffer and the hot-list buffers (ctr_renderer.c's end). */
    *(.bss.knightgpu_fc2_late)
    /* ofloader (after knightgpu FC; UNDERTALE only): the audio loader's kept-open
       files and their paths (z_ofloader.c). Named outside .bss.* so the main .bss line leaves it here. */
    *(.bss_omegaflowey_ofloader)
    /* ctrlui (after ofloader; both games): the Controls page's cursor (ctr_ctrlui.c). */
    *(.bss.ctrlui_late)
    /* GPU kick (last, after ctrlui; DELTARUNE New only, empty elsewhere):
       its prefix queue view and entries, the trace and the gate. */
    *(.bss.cheaplevers_kick_late)
    /* Omega Flowey (last, after the GPU kick; UNDERTALE only): the entries of romfs:/offdoom.bin, their
       count and the destroyed count (z_offkill.c). Named outside .bss.* so the main .bss line leaves it here. */
    *(.bss_omegaflowey_ifg)
    /* DELTARUNE on New 3DS only, empty elsewhere: the phase plan's
       readied set (z_phaseplan.c's ppRd; named outside .bss.* so z_phaseplan.o's catch-all leaves it here). */
    *(.bss_flowerhw_l2)
    /* gsfix (after flowerhw sun; DELTARUNE only, empty in UNDERTALE): its VRAM block list and
       hold state (ctr_renderer.c's end). */
    *(.bss.gsfix_late)
    /* sharebuf (after gsfix; DELTARUNE New only): its transients,
       the scratches it took over and the list (ctr_renderer_sharebuf.inc). */
    *(.bss.sharebuf_late)
    /* flowerhw cold (DELTARUNE New, last): the last room load's data.win and whether its room was a front-end room
       (z_drresid.c; named outside .bss.* so z_drresid.o's line leaves it here). */
    *(.bss_flowerhw_cold)
    /* drhitbox (after flowerhw cold; DELTARUNE only): runtime gate. */
    *(.bss.drhitbox_late)
    *z_drhitbox.o(.bss .bss.* COMMON)
    /* sharebuf G2 (after drhitbox; DELTARUNE New only): its slots and counters. */
    *(.bss.sharebuf_g2_late)
    /* flowerhw stfix (last, after sharebuf; DELTARUNE New only): the renderer that has
       smalltext's outer table (z_smalltext_dr.c; named outside .bss.* so the catch-alls leave it here). */
    *(.bss_flowerhw_stfix)
    /* g2log (DELTARUNE New only): the room its line was last
       logged in. Named outside .bss.* so ctr_renderer.o's lines above leave it here. */
    *(.bss_titancpu_g2log)
    /* dofl (after g2log; DELTARUNE only): the loader's kept-open
       files and their paths (z_ofloader.c). Named outside .bss.* so the main .bss line leaves it here. */
    *(.bss_titancpu_dofl)
    /* KM (after dofl; DELTARUNE New only):
       its chain, sealed entries, per-queue GPU-time records and gate (and the trace ring in gpukick-trace
       builds). The older .bss.cheaplevers_kick_late above keeps its place and size. */
    *(.bss.pacer_km5_late)
    *(.bss.weirdshd_pinwheel_late)
    /* omegaflowey pcorder (after weirdshd pinwheel; UNDERTALE only): the flag that
       marks the draw list after a pass that went on in its starting order (runner.c's end; named outside .bss.* so the
       catch-alls leave it here). */
    *(.bss_omegaflowey_pcorder)
    /* spdmemo (after omegaflowey pcorder; both games): its
       two entries (z_spdmemo.c; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.spdmemo_late)
    /* inisafe (after spdmemo; both games): the builtins its stubs lead to (z_inisafe.c;
       named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.inisafe_late)
    /* dndrel (after inisafe; UNDERTALE): the two builtins it leads to
       (z_dndrel.c). */
    *(.bss.dndrel_late)
    /* symkeep (after dndrel; UNDERTALE): the renderer and its copy
       array's address (z_symkeep.c). */
    *(.bss.symkeep_late)
    /* sleepflush (after inisafe; both games): its file system pointer, hook
       cookie and flag (z_sleepflush.c). */
    *(.bss.sleepflush_late)
    /* wrapfix (after symkeep; UNDERTALE): the draw_text_ext builtin it
       replaced (z_wrapfix.c). */
    *(.bss.wrapfix_late)
    /* overlayread (after sleepflush; both games): its copy of the overlay vtable and
       the original's address (z_overlayread.c). */
    *(.bss.overlayread_late)
    /* codeverify (after overlayread; UNDERTALE Old only): its 12 B of state
       (z_btlentry.c's end; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.codeverify_late)
    /* utfade (after overlayread; UNDERTALE only): z_utfade.c's statics (none in release builds; the
       probe's flag in utfadeprobe test builds). */
    *z_utfade.o(.bss .bss.* COMMON)
    /* utfade (UNDERTALE Old only): the doors' object indices and the door's read-ahead
       (z_btlentry.c's end; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.utfadea_late)
    /* datarefuse warn (after utfade; UNDERTALE only): the unsupported
       data.win's line for crash and hang reports, and the warning test's frame count in its test builds
       (z_datarefuse.c). */
    *(.bss.datarefuse_late)
    /* rosabl (after the datarefuse warn; both games): the watcher's pad copy, the
       combo, the hold and the held-back power-off flag (z_rosabl.c; named outside .bss.late.*). */
    *(.bss.rosabl_late)
    /* thinart r4: reviewed private EX-entry artwork, appended after landing inputs. */
    *(.bss.late.thinart)
    /* Two owned thread handles and the create/exit handshake. */
    *(.bss_auditfixg_r2_heartbeat)
    *(.bss_auditfixg_f2_heartbeat)
    /* utsdread (UNDERTALE only): whether the latest fatal
       line was an SD card read (z_argcrash.c's end; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.utsdread_late)
    /* utsdmem (after utsdread; UNDERTALE only): whether the data.win check's buffer
       allocation failed (ctr_data_version.c's end). */
    *(.bss.utsdmem_late)
    /* pacealign (after utsdmem; UNDERTALE only): the bench window edges waiting
       for the pacer's cut (z_pacealign.c; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.pacealign_late)
    /* The loading bar's draw gate and the fatal claim's guards (after pacealign;
       UNDERTALE only, empty in DELTARUNE):
       lsGate, the bar's draw gate (z_loadscreen.c's end), the crash-screen gate's state (z_argcrash.c's end), the
       fatal claim's clock (ctr_lab.c's end) and the save guard's state (ctr_file_system.c's end). Named outside
       .bss.late.* so the catch-alls leave them here; appended. */
    *(.bss.lshalt_late)
    *(.bss.argcrashfix_late)
    *(.bss.labfatal_late)
    *(.bss.saveguard_late)
    /* UNDERTALE only; empty in DELTARUNE: the Rosalina watcher's published handle and its create mark, and
       its entry and the crash-stop mark (ctr_rosalina.c's end), appended; named outside .bss.* so the file's
       own catch-all above leaves it here. */
    *(.bss_rosaquiet_late)
    /* UNDERTALE only; empty in DELTARUNE: the departing crash screen's repaint deadline (z_argcrash.c's end,
       CtrArgcrash_depart), appended the same way. */
    *(.bss_argdepart_late)
    /* Whether this LCD move actually preserved a console page; outside
       .bss.late.* so the earlier sorted catch-all cannot move existing state. */
    *(.bss.dlgtopguard_late)
    /* utcredepi (after .bss.dlgtopguard_late): empty in release builds. */
    *(.bss.utcredepi_late)
    /* credroll (after utcredepi; UNDERTALE only): the Credits page drawn
       last, its roll position and its latest line (z_credclip.c; named outside .bss.late.*). */
    *(.bss.credroll_late)
    /* thinart edge (after credroll): semantic border lookup, 12 B. */
    *(.bss.thinart_edge_late)
    /* bulletsplit (after thinart edge; UNDERTALE Old writerfront builds only): the waiting text
       (z_bulletsplit.c; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.bulletsplit_late)
    *z_bulletsplit.o(.bss .bss.* COMMON)
    /* saveaudit: original builtin pointers, after all existing statics. */
    *z_saveaudit_format.o(.bss .bss.* COMMON)
    *(.bss.saveauditfatal_late)
    /* gomusic (UNDERTALE only): the song-copy groups
       (ctr_audio_system.c's end; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.gomusic_late)
    /* sfxshed (after gomusic; UNDERTALE Old only): the room's sound plan as asked
       for (z_utsfx.c, read by utshedFinish; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.sfxshed_late)
    /* gounder (placed after audpar; UNDERTALE Old only): the shared decode's state
       (ctr_audio_system.c's end; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.gounder_late)
    /* menupress (after gounder; both games): the press being handled (ctr_optmenu.c). */
    *(.bss.menupress_late)
    /* homeaudio (after menupress; UNDERTALE only): the HOME hold's flag and voices (ctr_audio_system.c's end; named outside
       .bss.late.* so the catch-alls leave it here). */
    *(.bss.homeaudio_late)
    /* dlgblank (after homeaudio; UNDERTALE only): VBlank1's time and a clear waiting for it. */
    *(.bss.dlgblank_late)
    /* keep-lit (after every other append; UNDERTALE only): whether the bottom stays lit. */
    *z_keeplit.o(.bss .bss.* COMMON)
    /* rosalow (after keep-lit; UNDERTALE Old only): z_rosalow.c's state. */
    *(.bss.rosalow_late)
    /* First update (upd1), after keep-lit (the last S7 state) and rosalow's, in link order. */
    /* upd1-s7: pending-options snapshot, first after the lowering. */
    *(.bss.late.upd1)
    /* drawbatch seam copy (after upd1-s7; UNDERTALE only): the copies' slots and counters
       (ctr_renderer.c's end; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.drawbatch_late)
    /* entryload partial tiles (after drawbatch; UNDERTALE Old only): the font tiles it keeps and
       their cache (ctr_textures.c's end; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.entryload_late)
    /* thinrule (after entryload; UNDERTALE only): the whole-rows table's
       pointers and the data.win it was read for (z_thinrule.c; named outside .bss.late.* so the catch-alls leave it
       here). */
    *(.bss.thinrule_late)
    /* menufirst (after thinrule; UNDERTALE only): whether a vblank wait just came, ahead of the options
       menu's copy (ctr_optmenu.c's end; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.menufirst_late)
    /* dwkeep (after menufirst; UNDERTALE only): its layer's device table, the kept
       handle and path (z_dwkeep.c; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.dwkeep_late)
    /* labguard (after menufirst; UNDERTALE non-public builds only): z_labguard.c's state. */
    *z_labguard.o(.bss .bss.* COMMON)
    /* dimlight heap variant: one 4 B process-lifetime
       heap root, after menufirst; all other mutable state is allocated once. */
    *(.bss.late.dimlight)
    /* asgorelong (after menufirst; UNDERTALE only): the bubble clip's plans 3 to 15 and every plan's
       bookkeeping (z_smalltext.c's bcMore and bcAux; plans 0 to 2 stay in bc); named outside .bss.* so z_smalltext.o's
       line leaves it here. */
    *(.bss_asgorelong_late)
    /* tilenames (UNDERTALE Old only): the room visit its line
       count is for (z_utstall.c's end; named outside .bss.late.* so the catch-alls leave it here). */
    *(.bss.tilenames_late)
    /* crispread2 (UNDERTALE only):
       each bubble plan's 1 px gap lines (BC_SLOTS of them, 16) and whether the glyph being placed is
       on one (z_smalltext.c's end; named outside .bss.* so no catch-all takes it). */
    *(.bss_crispread2)
    /* bottomframe: three heap/context/cover root words. */
    *(.bss.late.bottomframe)
    /* UT Frame retirement: retain its old 12 B tail so no heap-boundary
       pointer changes. AAC hole markers exist only in the UT linker script. */
    __bottomframe_retired_bss_pad_start = ABSOLUTE(.);
    . += DEFINED(__aacout_text_retired_frame_start) ? 12 : 0;
    __bottomframe_retired_bss_pad_end = ABSOLUTE(.);
    /* bootahead (after bottomframe; UNDERTALE only): the menu song's
       name the game thread handed to the audio opener and the opener hasn't taken yet (ctr_bootahead.inc's
       bootaheadAsk, 4 B; named outside .bss.late.* so the catch-alls leave it here). Its code and constants are in the
       AAC slot (aacout.cmake). */
    *(.bss.bootahead_late)
    /* Old 1.0 envelope (relready-resize.md): CMakeLists.txt replaces this on UNDERTALE Old with 284 B of zeroed .bss;
       empty everywhere else. */
    /* RESIZE_BSS_RESERVE */
    /* shopsplit: 4 B ownership flags, appended after composed dv8q state. */
    *(.bss.late.shopsplit)
    /* z_battlesplitbsr.c's 1 B (the hold flag), then what development builds only
       carry (z_dimlight.c's backlight log records): appended after shopsplit's, so nothing before it moves. Named
       outside .bss.late.*, so the catch-all above leaves them here. */
    *(.bss.bsr_late)
    *(.bss.bsrdev_late)
    /* touchui: pointer to the registration/move marker heap, after existing state. */
    *(.bss.touchui_late)
    *(.bss.touchquiz_late)
    *(.bss.touchmenus_late)
    *(.bss.touchoverworld_late)
    *(.bss.touchname_late)
    /* S4 exclusive top-target loan descriptor; no GPU allocation. Outside
       .bss.late.* so ctr_renderer.o's earlier catchall cannot move old state. */
    *(.bss.dlgtop4)
    *(.bss_menulag)
    *(.bss.late.fpsghost)
    /* battlesplit22: the Split's top-margin records (UNDERTALE only). */
    *(.bss_bsmargin22_late)
    /* battlesplit W1: a moved fight's entry this frame (one byte; UNDERTALE only). */
    *(.bss_bsentry_late)
    /* battlesplit box-follow lift: the battle its state is for (UNDERTALE only). */
    *(.bss_bsfollow_late)
    /* stalecarry: the screen-move probe's state (UNDERTALE development builds only, empty in every release build). */
    *(.bss.stalecarry_late)
    /* exitfiles tail: the prepare mark and the held progress count (ctr_exit_files.c), appended. */
    *(.bss_exitfiles_late)
    /* bootbar: the setup bar's span and the hash's added time (UNDERTALE only). */
    *(.bss_bootbar_late)
    /* Game-over N: 48 B NOBITS, before test-only ballast. */
    *(.bss_gameoverscreen)
    /* battletouch: the menus' look and the draw hook's byte (CtrBattletouch_menuHide). */
    *(.bss_battletouchmenu)
    *(.bss_fpsghost_hintpage)
    /* battlesplit2 flash: the frame's cover notes and the two draws they pass on to (UNDERTALE only). */
    *(.bss_bsflash_late)
    /* battlesplit2 nap: Napstablook's way down in Mad Dummy's Split (UNDERTALE only). */
    *(.bss_bsnap_late)
    /* battlesplit2 hinge: the hinge rows in effect and settings.ini's line (UNDERTALE only). */
    *(.bss_bshinge_late)
    *(.bss_undlg_speech)
    /* framelead's audio lead (build.sh leadaudio, UT Old test builds only, empty in every other build). */
    *(.bss_frameleadaudio_late)
    /* firebreak: the watched draw and the fine run's draw (UNDERTALE Old only). Appended after every earlier late
        static, so none moves. */
    *(.bss_firebreak_late)
    *(.bss_gameoverwait)
    /* castnext (UNDERTALE with Tremor): its 16 B (ctr_castnext.inc), appended. */
    *(.bss_castnext)
    *(.bss_g45ghost_late)
    *(.bss.shopmove_late)
    *(.bss_splitall_g100_corner)
    *(.bss_bottomrgb8_counter)
    *(.bss_midfight)
    *(.bss_storyhitch)
    *(.bss_drawbasepmu)
    /* instpool (UNDERTALE only, empty in DELTARUNE): the list's head and counts (12 B). */
    *(.bss_instpool)
    /* cdtopup (UNDERTALE only, empty in DELTARUNE): the top-up's state and the [pool] counts. */
    *(.bss_cdtopup)
    *(.bss_storyhitch_heap_skip)
    *(.bss_rosawatch)
    *(.bss_inputaudit)
    *(.bss_silentaudit)
    *(.bss_splitall_stylus)
    *(.bss_splitall_steered)
    *(.bss_benchpanel)
    /* audioid (UNDERTALE only): ctr_audioid.inc's two counts and its log-line state (44 B, NOBITS). */
    *(.bss_audioid)
    /* audiolock (UNDERTALE Old only): the three locks' counts of ctr_audiolock.inc (168 B). */
    *(.bss_audiolock)
    /* memreclaim (UNDERTALE Old only): z_memreclaim.c's two counts of the top screen buffers (2 B); then its test word's
       thread table (build.sh stackpeak; empty in every other build). */
    *(.bss_memreclaim)
    *(.bss_memreclaimtest)
    /* asgstep (as above): the bound entries, the run's state and the sin, sin/cos and motion memos (NOBITS). */
    *(.bss_asgstep)
    /* asgstep's load-time mark (z_asgstep.c asb: the data.win the load check passed and its VM, 8 B), after the unit's
       state so every address .bss_asgstep had stays. */
    *(.bss_asgbind)
    *(.bss_perfsignals)
    *(.bss_vertex_ring)
    *(.bss.dropin)
    /* exitsafe: the worker fatal's pending record. */
    *(.bss_exitsafe_fatal)
    /* btdrag: the stylus scheme from settings.ini and --ini (2 B). */
    *(.bss_btdrag_late)
    /* drawpath (a CTRPORT_DRAWPATH build only; empty otherwise): ctr_drawpath.inc's state pointer. */
    *(.bss_drawpath)
    /* stripfront: the front's row table and lookups (z_stripfront.c; stripfront builds only). */
    *(.bss.stripfront_late)
    *z_stripfront.o(.bss .bss.* COMMON)
    /* lever1: its arm bit and counts (diag/ctr_lever1.inc; CTRPORT_LEVER1 measurement builds only). */
    *(.bss_lever1)
    *(.bss_probeadmit)

    /* Exact Step: its direction-cache pointer and the verified event run. */
    *z_step_motion.o(.bss .bss.* COMMON)
    *z_step_angle.o(.bss .bss.* COMMON)
    /* listflush (a build with build.sh's listflush word only; empty otherwise): ctr_listflush.c's kernel-flush answer,
       so a listflush build's ordinary .bss keeps the default's addresses (chainc4: in ctr_memory.o it moved
       overflowCount +4 B). */
    *(.bss_listflush)
    /* The play table's state and encounter latch, appended for UNDERTALE Old play builds. */
    *(.bss.play_state_late)
    /* asgstep8 (as above): the cleanup's destroyed instances with their draw ranks (132 B; development builds
       +12 B of counts). */
    *(.bss_asgstep8)
    /* presentpub (every CTRPORT_DRAWPATH build, a release with the draw path included; empty otherwise): the spare
       page's owner and the frame's intent. Appended at rcjoin r15, so no late static of the frozen release moves. */
    *(.bss_presentpub)
    /* gspswap (UNDERTALE only; empty in DELTARUNE): z_gspglyph.c's tables, after every base late-bss line so no base
        late static moves (2,336 B). */
    *(.bss_gspswap_late)
    /* livelist (as above): the epoch and the lists' table, generation and three heap pointers (NOBITS). */
    *(.bss_livelist)
    *(.bss_heldblack_late)
    *(.bss_btdrag_route)
    *(.bss_touchorig)
    /* heat: Pyrope's Heat replay statics (12 B), after the statics placed before them. */
    *(.bss_heat)
    *(.bss.textship_late)
    /* omegahold (UNDERTALE's 3DS bench; empty-cost in play): bench_script.c's scope index (the VM and data file it
       was built for, its slot count and heap table; 20 B NOBITS), appended so no late static before it moves. */
    *(.bss_omegahold)
    *(.bss_floweyentry)
    *(.bss_uifix4)
    /* borderrun (UNDERTALE Old only, empty elsewhere): the skip flag, the run table's pointer
       (the table is the heap's, made at the first wall's call) and the off flag (z_borderrun.c). */
    *(.bss_borderrun)
    /* cdpool (FS_POOL; UNDERTALE Old only, empty elsewhere): the table pool's 80 slots a size
       and the top-up's state (z_cdpool.c); colline_gm14.c's cdCapLog2, cdPool and cdPoolCount keep their places in
       .bss.cdcap_late (the 24-slot cdPool unused there). */
    *(.bss_cdpool)
    /* twocam (empty outside two-camera builds): the camera's writable state (twocam_bss.h), after every
       release static, so no late static of the no-camera link moves; only post-camera statics and ballast follow. */
    *(.bss_twocam)
    /* Post-camera areas' statics (late-order.json post_camera_areas "bss"), after the camera's, in area order, so the
       camera's statics keep their places; each matches nothing unless its unit is in the build. origsans: its plain-run
       count and frame marks (ctr_renderer.c). roomcache: its arena pointer (z_roomcache.c). kick: K's state pointer, a
       no-state count and its phase (ctr_gpu_twocam.inc). */
    *(.bss_origsans)
    /* slamghost: the Trackpad slam ride's last SOUL place and flight axis (z_battletouch.c). */
    *(.bss_slamghost)
    *(.bss_roomcache)
    *(.bss_kick)
    /* trackpadshake: view 0's rest and shaken places and the frame's sample, the beginView hook's next and base
       (z_touch_original.c). */
    *(.bss_trackpadshake)
    /* hgcam: the Hyper Goner handler's saved entries, the room's floor and the cover (diag/ctr_m0b_hgargs.inc). */
    *(.bss_hgcam)
    *(.bss_shopcentre)
    /* hintsafe: the last refused hint's battle, a swap's refusal for the Step, the menu hint's turn and the log's
       hold (z_battletouch.c). */
    *(.bss_hintsafe)
    /* hintsafe2: the FIRE prompt's band taken this stretch, the twin's ink page and the page an earlier decision
       admitted (z_battletouch.c). */
    *(.bss_hintsafe2)
    *(.bss_asgroll)
    /* g140gate: So Sorry's attack gate's one wait (play_gate.c, CtrFlightGateWait) and its papers' record (m0bPapers). */
    *(.bss_g140gate)
    /* gosplit: the Split Game Over room's state (ctr_gameoverscreen.inc's goSplit). */
    *(.bss_gosplit)
    /* wide3doff: the backstop's one logged-refusal flag (z_wide3doff.c), and on New memreclaim's two counts of the top
       screen buffers (z_memreclaim.c). */
    *(.bss_wide3doff)
    *(.bss_omegatop)
    /* newgame (UNDERTALE Old, empty elsewhere): the boot's one new-game decision (z_newgame.c's
        ng, 1 B). */
    *(.bss_newgame)
    /* undyswipe: 32 B for the selector and the current Draw's replaced table entry. */
    *(.bss_undyswipe)
    /* soulentry: the entry trial's stand-in pointer (z_battlesplit.c's bsSeStandIn, 4 B). */
    *(.bss_soulentry)
    /* fieldfade: the held field widths, their last frame and this present's fade (z_touch_original.c). */
    *(.bss_fieldfade)
    /* origdust (UNDERTALE, empty in DELTARUNE): z_utkill_swarm.c's births a Draw pass leaves
       behind its cursor (16 B), and in testpage lab builds only the wide runs' counts and refusal switch. */
    *(.bss_origdust)
    /* bluejump: the flick window's samples (18 B), and the gallery's preset index (1 B, gallery only). */
    *(.bss_bluejump)
    /* twinone: the renderer whose last present showed the twin's menu, and that menu's id (tw1Receipt, tw1Menu, 8 B). */
    *(.bss_twinone)
    /* quickahead: the quick scene found for the room, its trigger's object, and an arm's admission counts. */
    *(.bss_quickahead)
    *(.bss_quizblackout)
    /* ballast (build.sh ballast test builds only, empty in every release build): z_ballast.c's state, last, so a
       ballast build keeps every late static's address of the release build. Keep this line last in late .bss; new
       appends go above this comment. Its code and constants are in the AAC slots (aacout.cmake). */
    *(.bss.ballast_late)
    /* 3dsxtool refuses a segment whose size isn't a multiple of 4 ("The segments is not word-aligned!"), and this
       block ends the RW segment: late statics of odd sizes (bools) would end it off a word. */
    . = ALIGN(4);
  }
  /* 3dsx.ld set these just before this block; crt0 clears .bss up to __bss_end__, so move both past the late
     statics. */
  __bss_end__ = .;
  __end__ = ABSOLUTE(.);
}
INSERT AFTER .bss;

/* Each reserve really ends where the next segment starts. */
ASSERT(ADDR(.rodata) == __cold_text_limit, ".rodata does not start at the end of the cold text")
ASSERT(ADDR(.data) == __late_rodata_limit, ".data does not start at the end of the late constants reserve")
