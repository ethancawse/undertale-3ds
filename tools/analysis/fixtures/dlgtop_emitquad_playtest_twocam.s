@@ o3ds ordinary
emitQuad:
.LVL19026:
.LFB489:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL19027:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL19028:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L18877
.LVL19029:
.L18855:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L18857
	mov	r0, r5
.LVL19030:
	bl	transparentDrawIsNoop
.LVL19031:
	cmp	r0, #0
	bne	.L18854
.L18857:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L18858
	mov	r0, r5
	bl	recordingSurface
.LVL19032:
	cmp	r0, #0
	beq	.L18860
.LBB33773:
	ldr	r3, .L18882+12
	ldrb	r2, [r3, #2031]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18878
.LVL19033:
.L18854:
.LBE33773:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL19034:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL19035:
.L18858:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL19036:
	cmp	r0, #0
	bne	.L18854
	mov	r0, r5
	bl	recordingSurface
.LVL19037:
	subs	r1, r0, #0
	beq	.L18860
	vldr.32	s3, .L18882
.LVL19038:
	mov	r3, r7
	mov	r0, r5
.LVL19039:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL19040:
	vmov.f32	s1, s3
.LVL19041:
	vmov.f32	s0, s3
.LVL19042:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL19043:
	b	.L18854
.LVL19044:
.L18860:
	vldr.32	s15, .L18882+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L18879
.L18861:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL19045:
	mov	r2, #6
	bl	reserveBatch
.LVL19046:
	subs	r3, r0, #0
	beq	.L18854
.LBB33774:
.LBI33774:
.LBB33775:
	ldr	r2, .L18882+16
	ldrb	r2, [r2, #4]	@ zero_extendqisi2
.LBE33775:
.LBE33774:
	tst	r2, #1
	bne	.L18880
.LVL19047:
.L18862:
	add	r5, r5, #12288
.LVL19048:
	ldr	r2, [r5, #584]	@ float
.LVL19049:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL19050:
	ldr	r0, [r4]	@ unaligned
.LVL19051:
.LBB33776:
.LBI33776:
.LBB33777:
	vstr.32	s18, [r3, #12]
.LVL19052:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL19053:
.LBE33777:
.LBE33776:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL19054:
	ldr	lr, [r4, #4]	@ unaligned
.LVL19055:
.LBB33778:
.LBI33778:
.LBB33779:
	vstr.32	s19, [r3, #36]
.LVL19056:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL19057:
.LBE33779:
.LBE33778:
	ldr	ip, [r6, #8]	@ float
.LVL19058:
	ldr	lr, [r7, #8]	@ float
.LVL19059:
	ldr	r1, [r4, #8]	@ unaligned
.LVL19060:
.LBB33780:
.LBI33780:
.LBB33781:
	vstr.32	s19, [r3, #60]
.LVL19061:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE33781:
.LBE33780:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL19062:
.LBB33783:
.LBB33782:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL19063:
.LBE33782:
.LBE33783:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L18881
	ldr	lr, [r6]	@ float
.LVL19064:
	ldr	r4, [r7]	@ float
.LVL19065:
.LBB33784:
.LBI33784:
.LBB33785:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL19066:
.LBE33785:
.LBE33784:
	ldr	r0, [r6, #8]	@ float
.LVL19067:
	ldr	lr, [r7, #8]	@ float
.LVL19068:
.LBB33786:
.LBI33786:
.LBB33787:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL19069:
.LBE33787:
.LBE33786:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL19070:
.LBB33788:
.LBI33788:
.LBB33789:
	vstr.32	s18, [r3, #132]
.LVL19071:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL19072:
.LBE33789:
.LBE33788:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL19073:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL19074:
.L18877:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L18855
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L18855
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL19075:
	cmp	r1, #0
	bne	.L18855
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL19076:
	b	.L18854
.LVL19077:
.L18879:
	vldr.32	s15, .L18882+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L18861
.LVL19078:
.L18881:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL19079:
.LBB33790:
.LBI33790:
.LBB33791:
	vstr.32	s18, [r3, #84]
.LVL19080:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL19081:
.LBE33791:
.LBE33790:
	b	.L18854
.LVL19082:
.L18880:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL19083:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL19084:
	ldr	r3, [sp, #12]
	b	.L18862
.LVL19085:
.L18878:
.LBB33792:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L18882+20
.LVL19086:
	strb	r2, [r3, #2031]
.LBE33792:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL19087:
.LBB33793:
	b	logWarn
.LVL19088:
.L18883:
	.align	2
.L18882:
	.word	0
	.word	981467136
	.word	1065353216
	.word	.LANCHOR24
	.word	.LANCHOR7
	.word	.LC448
.LBE33793:
.LFE489:
	.size	emitQuad, .-emitQuad
@@ o3ds helper
emitQuad:
.LVL19702:
.LFB489:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL19703:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL19704:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L19777
.LVL19705:
.L19755:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L19757
	mov	r0, r5
.LVL19706:
	bl	transparentDrawIsNoop
.LVL19707:
	cmp	r0, #0
	bne	.L19754
.L19757:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L19758
	mov	r0, r5
	bl	recordingSurface
.LVL19708:
	cmp	r0, #0
	beq	.L19760
.LBB34318:
	ldr	r3, .L19782+12
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L19778
.LVL19709:
.L19754:
.LBE34318:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL19710:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL19711:
.L19758:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL19712:
	cmp	r0, #0
	bne	.L19754
	mov	r0, r5
	bl	recordingSurface
.LVL19713:
	subs	r1, r0, #0
	beq	.L19760
	vldr.32	s3, .L19782
.LVL19714:
	mov	r3, r7
	mov	r0, r5
.LVL19715:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL19716:
	vmov.f32	s1, s3
.LVL19717:
	vmov.f32	s0, s3
.LVL19718:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL19719:
	b	.L19754
.LVL19720:
.L19760:
	vldr.32	s15, .L19782+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L19779
.L19761:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL19721:
	mov	r2, #6
	bl	reserveBatch
.LVL19722:
	subs	r3, r0, #0
	beq	.L19754
.LBB34319:
.LBI34319:
.LBB34320:
	ldr	r2, .L19782+16
	ldrb	r2, [r2]	@ zero_extendqisi2
.LBE34320:
.LBE34319:
	tst	r2, #1
	bne	.L19780
.LVL19723:
.L19762:
	add	r5, r5, #12288
.LVL19724:
	ldr	r2, [r5, #584]	@ float
.LVL19725:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL19726:
	ldr	r0, [r4]	@ unaligned
.LVL19727:
.LBB34321:
.LBI34321:
.LBB34322:
	vstr.32	s18, [r3, #12]
.LVL19728:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL19729:
.LBE34322:
.LBE34321:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL19730:
	ldr	lr, [r4, #4]	@ unaligned
.LVL19731:
.LBB34323:
.LBI34323:
.LBB34324:
	vstr.32	s19, [r3, #36]
.LVL19732:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL19733:
.LBE34324:
.LBE34323:
	ldr	ip, [r6, #8]	@ float
.LVL19734:
	ldr	lr, [r7, #8]	@ float
.LVL19735:
	ldr	r1, [r4, #8]	@ unaligned
.LVL19736:
.LBB34325:
.LBI34325:
.LBB34326:
	vstr.32	s19, [r3, #60]
.LVL19737:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE34326:
.LBE34325:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL19738:
.LBB34328:
.LBB34327:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL19739:
.LBE34327:
.LBE34328:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L19781
	ldr	lr, [r6]	@ float
.LVL19740:
	ldr	r4, [r7]	@ float
.LVL19741:
.LBB34329:
.LBI34329:
.LBB34330:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL19742:
.LBE34330:
.LBE34329:
	ldr	r0, [r6, #8]	@ float
.LVL19743:
	ldr	lr, [r7, #8]	@ float
.LVL19744:
.LBB34331:
.LBI34331:
.LBB34332:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL19745:
.LBE34332:
.LBE34331:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL19746:
.LBB34333:
.LBI34333:
.LBB34334:
	vstr.32	s18, [r3, #132]
.LVL19747:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL19748:
.LBE34334:
.LBE34333:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL19749:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL19750:
.L19777:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L19755
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L19755
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL19751:
	cmp	r1, #0
	bne	.L19755
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL19752:
	b	.L19754
.LVL19753:
.L19779:
	vldr.32	s15, .L19782+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L19761
.LVL19754:
.L19781:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL19755:
.LBB34335:
.LBI34335:
.LBB34336:
	vstr.32	s18, [r3, #84]
.LVL19756:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL19757:
.LBE34336:
.LBE34335:
	b	.L19754
.LVL19758:
.L19780:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL19759:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL19760:
	ldr	r3, [sp, #12]
	b	.L19762
.LVL19761:
.L19778:
.LBB34337:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L19782+20
.LVL19762:
	strb	r2, [r3]
.LBE34337:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL19763:
.LBB34338:
	b	logWarn
.LVL19764:
.L19783:
	.align	2
.L19782:
	.word	0
	.word	981467136
	.word	1065353216
	.word	logged_.27
	.word	shopTrace
	.word	.LC448
.LBE34338:
.LFE489:
	.size	emitQuad, .-emitQuad
@@ o3ds helperdefs
	.bss
logged_.27:
	.space	1
	.size	logged_.27, 1
	.section	.rodata.str1.4
	.align	2
.LC448:
	.ascii	"Renderer: drawing a surface onto a surface larger t"
	.ascii	"han %d pixels is not supported\012\000"
	.section	.bss_shopcentre,"aw",%nobits @,"aw"
	.type	shopTrace, %object
	.size	shopTrace, 1
shopTrace:
	.space	1
	.align	2
	.type	shopState, %object
	.size	shopState, 4
shopState:
	.space	4
@@ n3ds ordinary
emitQuad:
.LVL17107:
.LFB489:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL17108:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL17109:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L17207
.LVL17110:
.L17185:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L17187
	mov	r0, r5
.LVL17111:
	bl	transparentDrawIsNoop
.LVL17112:
	cmp	r0, #0
	bne	.L17184
.L17187:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L17188
	mov	r0, r5
	bl	recordingSurface
.LVL17113:
	cmp	r0, #0
	beq	.L17190
.LBB29835:
	ldr	r3, .L17212+12
	ldrb	r2, [r3, #1947]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17208
.LVL17114:
.L17184:
.LBE29835:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17115:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17116:
.L17188:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL17117:
	cmp	r0, #0
	bne	.L17184
	mov	r0, r5
	bl	recordingSurface
.LVL17118:
	subs	r1, r0, #0
	beq	.L17190
	vldr.32	s3, .L17212
.LVL17119:
	mov	r3, r7
	mov	r0, r5
.LVL17120:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL17121:
	vmov.f32	s1, s3
.LVL17122:
	vmov.f32	s0, s3
.LVL17123:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL17124:
	b	.L17184
.LVL17125:
.L17190:
	vldr.32	s15, .L17212+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L17209
.L17191:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL17126:
	mov	r2, #6
	bl	reserveBatch
.LVL17127:
	subs	r3, r0, #0
	beq	.L17184
.LBB29836:
.LBI29836:
.LBB29837:
	ldr	r2, .L17212+16
	ldrb	r2, [r2, #4]	@ zero_extendqisi2
.LBE29837:
.LBE29836:
	tst	r2, #1
	bne	.L17210
.LVL17128:
.L17192:
	add	r5, r5, #12288
.LVL17129:
	ldr	r2, [r5, #584]	@ float
.LVL17130:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL17131:
	ldr	r0, [r4]	@ unaligned
.LVL17132:
.LBB29838:
.LBI29838:
.LBB29839:
	vstr.32	s18, [r3, #12]
.LVL17133:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL17134:
.LBE29839:
.LBE29838:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL17135:
	ldr	lr, [r4, #4]	@ unaligned
.LVL17136:
.LBB29840:
.LBI29840:
.LBB29841:
	vstr.32	s19, [r3, #36]
.LVL17137:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL17138:
.LBE29841:
.LBE29840:
	ldr	ip, [r6, #8]	@ float
.LVL17139:
	ldr	lr, [r7, #8]	@ float
.LVL17140:
	ldr	r1, [r4, #8]	@ unaligned
.LVL17141:
.LBB29842:
.LBI29842:
.LBB29843:
	vstr.32	s19, [r3, #60]
.LVL17142:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE29843:
.LBE29842:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL17143:
.LBB29845:
.LBB29844:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL17144:
.LBE29844:
.LBE29845:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L17211
	ldr	lr, [r6]	@ float
.LVL17145:
	ldr	r4, [r7]	@ float
.LVL17146:
.LBB29846:
.LBI29846:
.LBB29847:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL17147:
.LBE29847:
.LBE29846:
	ldr	r0, [r6, #8]	@ float
.LVL17148:
	ldr	lr, [r7, #8]	@ float
.LVL17149:
.LBB29848:
.LBI29848:
.LBB29849:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL17150:
.LBE29849:
.LBE29848:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL17151:
.LBB29850:
.LBI29850:
.LBB29851:
	vstr.32	s18, [r3, #132]
.LVL17152:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL17153:
.LBE29851:
.LBE29850:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17154:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17155:
.L17207:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17185
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17185
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL17156:
	cmp	r1, #0
	bne	.L17185
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL17157:
	b	.L17184
.LVL17158:
.L17209:
	vldr.32	s15, .L17212+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L17191
.LVL17159:
.L17211:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL17160:
.LBB29852:
.LBI29852:
.LBB29853:
	vstr.32	s18, [r3, #84]
.LVL17161:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL17162:
.LBE29853:
.LBE29852:
	b	.L17184
.LVL17163:
.L17210:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL17164:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL17165:
	ldr	r3, [sp, #12]
	b	.L17192
.LVL17166:
.L17208:
.LBB29854:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L17212+20
.LVL17167:
	strb	r2, [r3, #1947]
.LBE29854:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL17168:
.LBB29855:
	b	logWarn
.LVL17169:
.L17213:
	.align	2
.L17212:
	.word	0
	.word	981467136
	.word	1065353216
	.word	.LANCHOR19
	.word	.LANCHOR5
	.word	.LC448
.LBE29855:
.LFE489:
	.size	emitQuad, .-emitQuad
@@ n3ds helper
emitQuad:
.LVL17629:
.LFB489:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL17630:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL17631:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L17950
.LVL17632:
.L17928:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L17930
	mov	r0, r5
.LVL17633:
	bl	transparentDrawIsNoop
.LVL17634:
	cmp	r0, #0
	bne	.L17927
.L17930:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L17931
	mov	r0, r5
	bl	recordingSurface
.LVL17635:
	cmp	r0, #0
	beq	.L17933
.LBB30152:
	ldr	r3, .L17955+12
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17951
.LVL17636:
.L17927:
.LBE30152:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17637:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17638:
.L17931:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL17639:
	cmp	r0, #0
	bne	.L17927
	mov	r0, r5
	bl	recordingSurface
.LVL17640:
	subs	r1, r0, #0
	beq	.L17933
	vldr.32	s3, .L17955
.LVL17641:
	mov	r3, r7
	mov	r0, r5
.LVL17642:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL17643:
	vmov.f32	s1, s3
.LVL17644:
	vmov.f32	s0, s3
.LVL17645:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL17646:
	b	.L17927
.LVL17647:
.L17933:
	vldr.32	s15, .L17955+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L17952
.L17934:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL17648:
	mov	r2, #6
	bl	reserveBatch
.LVL17649:
	subs	r3, r0, #0
	beq	.L17927
.LBB30153:
.LBI30153:
.LBB30154:
	ldr	r2, .L17955+16
	ldrb	r2, [r2]	@ zero_extendqisi2
.LBE30154:
.LBE30153:
	tst	r2, #1
	bne	.L17953
.LVL17650:
.L17935:
	add	r5, r5, #12288
.LVL17651:
	ldr	r2, [r5, #584]	@ float
.LVL17652:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL17653:
	ldr	r0, [r4]	@ unaligned
.LVL17654:
.LBB30155:
.LBI30155:
.LBB30156:
	vstr.32	s18, [r3, #12]
.LVL17655:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL17656:
.LBE30156:
.LBE30155:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL17657:
	ldr	lr, [r4, #4]	@ unaligned
.LVL17658:
.LBB30157:
.LBI30157:
.LBB30158:
	vstr.32	s19, [r3, #36]
.LVL17659:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL17660:
.LBE30158:
.LBE30157:
	ldr	ip, [r6, #8]	@ float
.LVL17661:
	ldr	lr, [r7, #8]	@ float
.LVL17662:
	ldr	r1, [r4, #8]	@ unaligned
.LVL17663:
.LBB30159:
.LBI30159:
.LBB30160:
	vstr.32	s19, [r3, #60]
.LVL17664:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE30160:
.LBE30159:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL17665:
.LBB30162:
.LBB30161:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL17666:
.LBE30161:
.LBE30162:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L17954
	ldr	lr, [r6]	@ float
.LVL17667:
	ldr	r4, [r7]	@ float
.LVL17668:
.LBB30163:
.LBI30163:
.LBB30164:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL17669:
.LBE30164:
.LBE30163:
	ldr	r0, [r6, #8]	@ float
.LVL17670:
	ldr	lr, [r7, #8]	@ float
.LVL17671:
.LBB30165:
.LBI30165:
.LBB30166:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL17672:
.LBE30166:
.LBE30165:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL17673:
.LBB30167:
.LBI30167:
.LBB30168:
	vstr.32	s18, [r3, #132]
.LVL17674:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL17675:
.LBE30168:
.LBE30167:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17676:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17677:
.L17950:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17928
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17928
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL17678:
	cmp	r1, #0
	bne	.L17928
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL17679:
	b	.L17927
.LVL17680:
.L17952:
	vldr.32	s15, .L17955+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L17934
.LVL17681:
.L17954:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL17682:
.LBB30169:
.LBI30169:
.LBB30170:
	vstr.32	s18, [r3, #84]
.LVL17683:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL17684:
.LBE30170:
.LBE30169:
	b	.L17927
.LVL17685:
.L17953:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL17686:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL17687:
	ldr	r3, [sp, #12]
	b	.L17935
.LVL17688:
.L17951:
.LBB30171:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L17955+20
.LVL17689:
	strb	r2, [r3]
.LBE30171:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL17690:
.LBB30172:
	b	logWarn
.LVL17691:
.L17956:
	.align	2
.L17955:
	.word	0
	.word	981467136
	.word	1065353216
	.word	logged_.93
	.word	shopTrace
	.word	.LC448
.LBE30172:
.LFE489:
	.size	emitQuad, .-emitQuad
@@ n3ds helperdefs
	.bss
logged_.93:
	.space	1
	.size	logged_.93, 1
	.section	.rodata.str1.4
	.align	2
.LC448:
	.ascii	"Renderer: drawing a surface onto a surface larger t"
	.ascii	"han %d pixels is not supported\012\000"
	.section	.bss_shopcentre,"aw",%nobits @,"aw"
	.type	shopTrace, %object
	.size	shopTrace, 1
shopTrace:
	.space	1
	.align	2
	.type	shopState, %object
	.size	shopState, 4
shopState:
	.space	4
