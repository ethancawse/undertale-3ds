# Extend the installed 3dsx.ld, not a fork of the SDK's CRT, TLS or segment layout.
# Match each insertion point exactly once: a changed SDK script needs review, not a partial patch.
function(ctrport_plain_s_replace needle replacement)
    string(FIND "${script}" "${needle}" first)
    string(FIND "${script}" "${needle}" last REVERSE)
    if(first LESS 0 OR NOT first EQUAL last)
        message(FATAL_ERROR "plain-s: expected one '${needle}' in ${sdk_script}")
    endif()
    string(REPLACE "${needle}" "${replacement}" script "${script}")
    set(script "${script}" PARENT_SCOPE)
endfunction()

function(ctrport_plain_s_linker sdk_script output drawcheck)
    file(READ "${sdk_script}" script)
    # Future producers use .text[.<name>], .text.hot.*, .text.cold.*, .text.camera.*,
    # .rodata.*, .data.* and .bss.*. Code normally takes object order; explicitly
    # outlined .post_hot.text.* follows the regular bodies so new rare paths do
    # not move later hot objects. .rodata.in_text.* is for literals that must stay
    # in RX. The other spellings below are legacy inputs, not new naming schemes.
    set(rx_inputs [=[
            .text .text.* .text_* .late.text .late.text.* .aacout.text.*
            .rodata.in_text.* .rodata.*_in_text .rodata_*_in_text
            .rodata_twocam .rodata_twocamspec
            .fatalflush .vidfix .heapfrag
            .auditfixg_*_text .cdcap_late .drawbatch_text .errtext_center_late
            .exitpanic_rosa_text .exitpanic_text .gmlstubs_bridge .hitbox_late
            .homesave_code .late_nopromo
            .omegaflowey_bubbleread .omegaflowey_flame .omegaflowey_ifg .omegaflowey_ofloader
            .pacer_arena .pacer_share .paintchg_lcdscope_code .roommap_builtin
            .repack_test .titancpu_dofl .touchname_text .touchqueue_text .touchui_text
            .usstop_keep_text .utring_sw]=])
    set(ax "INPUT_SECTION_FLAGS (SHF_ALLOC & SHF_EXECINSTR & !SHF_WRITE)")
    set(literals "INPUT_SECTION_FLAGS (SHF_ALLOC & !SHF_EXECINSTR & !SHF_WRITE)")
    set(sdk_rx_inputs .glue_7 .glue_7t .stub .gnu.warning .gnu.linkonce.t*)
    foreach(section IN LISTS sdk_rx_inputs)
        ctrport_plain_s_replace("\t\t*(${section})" "        ${ax} *(${section})")
    endforeach()
    string(JOIN " " sdk_rx_inputs ${sdk_rx_inputs})
    ctrport_plain_s_replace("\t\tKEEP( *(.crt0) )\n\t\tKEEP( *(.init) )"
        "        KEEP(${ax} *(.crt0))\n        KEEP(${ax} *(.init))\n        HIDDEN(__plain_crt_end = ABSOLUTE(.));")
    ctrport_plain_s_replace("\t\t*(.text)\n\t\t*(.text.*)"
        "        HIDDEN(__plain_body_start = ABSOLUTE(.));\n        ${ax} *(${rx_inputs})\n        ${ax} *(.post_hot.text.*)")
    # PACER_ARENA_LOG needs the last executable input end, not RX literals or ALIGN fill.
    # If .fini or the body is empty, carry the preceding executable end across SDK alignment.
    ctrport_plain_s_replace("\t\t. = ALIGN(4);\n\n\t\t/* .fini */\n\t\tKEEP( *(.fini) )"
        "        HIDDEN(__plain_body_end = ABSOLUTE(.));
        . = ALIGN(4);
        HIDDEN(__plain_fini_start = ABSOLUTE(.));
        KEEP(${ax} *(.fini))
        __late_text_end = ABSOLUTE(ABSOLUTE(.) != __plain_fini_start ? . :
            __plain_body_end != __plain_body_start ? __plain_body_end : __plain_crt_end);
        ${literals} *(${rx_inputs})
        ${literals} *(${sdk_rx_inputs})
        KEEP(${literals} *(.crt0 .init .fini))")

    ctrport_plain_s_replace("\t\t*(.rodata)\n\t\t*(.roda)\n\t\t*(.rodata.*)" [=[
        INPUT_SECTION_FLAGS (!SHF_WRITE & !SHF_EXECINSTR) *(
            .rodata .roda .rodata.* .rodata_* .late.rodata .late.rodata.* .aacout.rodata.*
            .heapfrag_rodata .drawbatch_text_ro .flowerhw_cold_ro .homesave_const .late_nopromo_ro
            .omegaflowey_ifg_ro .omegaflowey_ofloader_ro .pacer_arena_ro .pacer_share_ro
            .paintchg_lcdscope_const .repack_test_ro .titancpu_dofl_ro
            .touchname_ro .touchqueue_ro .touchui_ro)
]=])
    if(drawcheck)
        # Keep its build ID in the loaded RO bytes that the recorder and package reader both inspect.
        ctrport_plain_s_replace("\t\t__tdata_align = .;" [=[
        __dc_build_id = ABSOLUTE(.);
        KEEP(*(.note.gnu.build-id))
        __dc_build_id_end = ABSOLUTE(.);
        __tdata_align = .;
]=])
    endif()
    ctrport_plain_s_replace("__exidx_end = .;" [=[
    __exidx_end = .;
    .eh_frame : { *(.eh_frame .eh_frame.*) } : rodata
    .gcc_except_table : { *(.gcc_except_table .gcc_except_table.*) } : rodata
]=])
    ctrport_plain_s_replace("\t\t*(.data)\n\t\t*(.data.*)" [=[
        INPUT_SECTION_FLAGS (!SHF_EXECINSTR) *(
            .data .data.* .data_* .late.data .late.data.* .pacer_arena_data .pacer_share_data)
        *(.got .got.*)
]=])
    ctrport_plain_s_replace("\t\t*(.bss)\n\t\t*(.bss.*)" [=[
        INPUT_SECTION_FLAGS (!SHF_EXECINSTR) *(.bss .bss.* .bss_* .late.bss .late.bss.*)
]=])
    # Debug and relocation metadata may be orphaned; live allocated input may not.
    # In particular neither writable text nor unclassified executable code may leak into RW.
    ctrport_plain_s_replace("/DISCARD/ : { *(.group .comment .note) }" [=[
    /DISCARD/ : { *(.group .comment .note) }
    .plain.unclassified : { INPUT_SECTION_FLAGS (SHF_ALLOC) *(*) } : NONE
    ASSERT(SIZEOF(.plain.unclassified) == 0, "plain-s: unclassified live input (see .plain.unclassified in the link map)")
]=])
    file(CONFIGURE OUTPUT "${output}" CONTENT "${script}" @ONLY)
endfunction()

function(ctrport_plain_s_speed target)
    # Remove late-fit -Os overrides; the remaining compile options
    # and launcher contracts still apply. These ten CMakeLists producers have
    # ARM call/operand, literal, or instruction-slot contracts.
    set(keep_size ctr_argui.c ctr_input.c z_battletouch.c z_layout.c z_loadscreen.c
        z_smalltext.c z_touchmute.c z_touchquiz.c z_touchshops.c z_writerfront.c)
    # H23 S also left these independently managed local recipes as written.
    list(APPEND keep_size z_audioboost.c z_fpsghost_hintpage.c z_gofps.c z_mexdlg_native.c)
    get_target_property(sources ${target} SOURCES)
    foreach(source IN LISTS sources)
        get_source_file_property(options "${source}" COMPILE_OPTIONS)
        if("-Os" IN_LIST options)
            get_filename_component(name "${source}" NAME)
            if(NOT name IN_LIST keep_size)
                list(REMOVE_ITEM options -Os)
                set_property(SOURCE "${source}" PROPERTY COMPILE_OPTIONS "${options}")
            endif()
        endif()
    endforeach()
endfunction()
