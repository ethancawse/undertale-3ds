@@ o3ds ordinary
presentBottom:
.LVL20254:
.LFB1079:
	@ args = 0, pretend = 0, frame = 72
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10}
	add	r5, r0, #12288
	ldr	r10, [r5, #440]
	sub	sp, sp, #84
	cmp	r10, #0
	beq	.L19296
	ldrb	r4, [r5, #3560]	@ zero_extendqisi2
	cmp	r4, #0
	beq	.L19416
.LVL20255:
.L19296:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL20256:
.L19416:
	str	r2, [sp, #8]
.LBB35695:
.LBB35696:
	ldrb	r2, [r5, #3204]	@ zero_extendqisi2
.LVL20257:
	mov	r9, r1
	cmp	r2, #0
	mov	r6, r0
.LBE35696:
.LBE35695:
.LVL20258:
.LBB35745:
.LBI35695:
.LBB35739:
	beq	.L19298
.LVL20259:
	ldr	r0, [r5, #3324]
.LVL20260:
	cmp	r0, #0
	strbeq	r0, [r5, #3204]
	beq	.L19298
	ldr	fp, [r0, #-16]
.LVL20261:
.LBE35739:
.LBE35745:
	vldr.32	s7, [r1, #4]	@ int
.LBB35746:
.LBB35740:
.LBB35697:
	cmp	fp, #0
.LBE35697:
.LBE35740:
.LBE35746:
	vldr.32	s6, [r1, #8]	@ int
.LBB35747:
.LBB35741:
	strb	r4, [r5, #3204]
.LBB35699:
.LVL20262:
	ble	.L19298
.LBE35699:
	vldr.32	s11, .L19424
	vldr.32	s18, .L19424+4
	vmov.f32	s8, s11
	vmov.f32	s10, s18
	add	r0, r0, #20
	add	r8, sp, #64
	add	r7, sp, #48
.LVL20263:
.L19300:
.LBB35700:
.LBB35698:
	add	r1, r0, #16
	stm	sp, {r7, r8}
	add	r3, sp, #44
	add	r2, sp, #40
	bl	recOpBounds
.LVL20264:
	vldr.32	s12, [sp, #40]
.LVL20265:
	vldr.32	s13, [sp, #44]
	vcmpe.f32	s12, s10
	vldr.32	s14, [sp, #48]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s18
	vldr.32	s15, [sp, #64]
	vmovle.f32	s10, s12
.LVL20266:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s8, s14
	vmovle.f32	s18, s13
.LVL20267:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s15
	vmovle.f32	s8, s14
.LVL20268:
	vmrs	APSR_nzcv, FPSCR
.LBE35698:
	add	r4, r4, #1
.LVL20269:
	vmovle.f32	s11, s15
.LVL20270:
	cmp	fp, r4
	add	r0, r0, #72
	bne	.L19300
.LBE35700:
.LVL20271:
	vldr.32	s13, .L19424+8
	vcmpe.f32	s10, #0
	vcvt.f32.s32	s15, s7
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s18, s13
	vcvt.f32.s32	s14, s6
	vmovle.f32	s10, s13
.LVL20272:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s8
	vmovle.f32	s18, s13
.LVL20273:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s11
	vmovle.f32	s8, s15
.LVL20274:
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s11, s14
.LVL20275:
	vcmpe.f32	s18, s11
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s10, s8
	movge	r2, #1
	movlt	r2, #0
	vmrs	APSR_nzcv, FPSCR
	orrge	r2, r2, #1
	cmp	r2, #0
	bne	.L19298
.LVL20276:
	vsub.f32	s14, s8, s10
	vldr.32	s13, .L19424+12
	vcmpe.f32	s14, s13
	vmrs	APSR_nzcv, FPSCR
	ble	.L19409
	vldr.32	s13, .L19424+44
	vdiv.f32	s16, s13, s14
.LVL20277:
.L19308:
	vsub.f32	s11, s11, s18
.LVL20278:
	vldr.32	s14, .L19424+48
	vmul.f32	s13, s11, s16
	vcmpe.f32	s13, s14
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s19, s13
	vdivgt.f32	s16, s14, s11
.LVL20279:
	vmulgt.f32	s19, s11, s16
.L19310:
	vldr.32	s13, .L19424+44
	vmov.f32	s0, s13
	vldr.32	s14, .L19424+40
	vmls.f32	s0, s15, s16
	vmul.f32	s0, s0, s14
	vstr.32	s8, [sp, #12]	@ int
	vstr.32	s10, [sp, #8]	@ int
.LVL20280:
	vstr.32	s13, [sp, #16]	@ int
	bl	floorf
.LVL20281:
	vldr.32	s10, [sp, #8]	@ int
	vmul.f32	s14, s10, s16
	vadd.f32	s15, s0, s14
	vcmpe.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s17, s0
.LVL20282:
	vldr.32	s8, [sp, #12]	@ int
	bmi	.L19312
	vmov.f32	s15, s0
	vldr.32	s13, [sp, #16]	@ int
	vmla.f32	s15, s8, s16
	vcmpe.f32	s15, s13
	vmrs	APSR_nzcv, FPSCR
	bgt	.L19312
.LVL20283:
.L19313:
	vmul.f32	s0, s18, s16
	bl	floorf
.LVL20284:
	ldrb	r9, [r5, #3480]	@ zero_extendqisi2
.LVL20285:
	vmov.f32	s18, s0
.LVL20286:
	cmp	r9, #0
	vldr.32	s15, .L19424+48
	bne	.L19417
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L19424+40
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL20287:
.LBB35701:
.LBB35702:
	mov	r2, #1
	mov	r3, #2
.LBE35702:
.LBE35701:
	add	r1, r5, #3488
	vstr.32	s0, [r1]
.LBB35705:
.LBB35703:
	mov	r0, r6
	strb	r2, [r5, #3480]
	strb	r9, [r5, #2932]
	strb	r3, [r5, #2956]
.LBE35703:
.LBE35705:
	vsub.f32	s18, s0, s18
.LVL20288:
.LBB35706:
.LBI35701:
.LBB35704:
	bl	applyBottomBacklight
.LVL20289:
.LBE35704:
.LBE35706:
	ldr	r10, [r5, #440]
.L19357:
	ldr	r2, [r5, #3500]
	sub	r1, r2, #1
	cmp	r1, #59
	bhi	.L19317
	ldr	r1, [r5, #3552]
	cmp	r1, #11
	addle	r0, r1, #3936
	addle	r0, r0, #12
	addle	r1, r1, #1
	strle	r1, [r5, #3552]
	strle	r2, [r6, r0, lsl #2]
	ldr	r1, [r5, #3556]
	cmp	r1, r2
	movlt	r1, r2
	str	r1, [r5, #3556]
.L19317:
	mov	r2, #18
	mov	r3, #0
	str	r2, [r5, #3484]
	ldr	r2, [r5, #3492]
	str	r3, [r5, #3500]
	add	r2, r2, #1
	str	r2, [r5, #3492]
.LVL20290:
.LBB35707:
.LBI35707:
.LBB35708:
	mov	r1, #3
	mov	r2, #255
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL20291:
.LBE35708:
.LBE35707:
.LBB35709:
.LBI35709:
.LBB35710:
	add	r3, r6, #16384
	str	r3, [sp, #8]
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L19319
.LVL20292:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL20293:
.L19319:
.LBE35710:
.LBE35709:
	mov	r0, r6
	bl	copyState
.LVL20294:
	mov	r0, r6
	bl	screenProjection
.LVL20295:
	mov	r9, #1
	mov	r3, #7
	mov	r1, #0
	mov	r2, #6
	mov	r0, r1
	str	r3, [sp, #4]
	str	r9, [sp]
	bl	C3D_AlphaBlend
.LVL20296:
	mov	r1, #0
	mov	r10, r1
.LBB35711:
	mov	fp, r10
.LVL20297:
.LBE35711:
	add	r3, r6, #20480
	ldrb	ip, [r3, #1616]	@ zero_extendqisi2
	add	r2, r6, #24576
	add	r0, r6, #28672
	str	ip, [sp, #24]
.LVL20298:
	ldrb	ip, [r2, #1464]	@ zero_extendqisi2
	strb	r1, [r3, #1616]
	strb	r1, [r2, #1464]
	str	r1, [r0, #544]
	ldr	r1, [sp, #8]
	str	ip, [sp, #28]
.LVL20299:
	strb	r9, [r1, #3416]
.LBB35727:
.LVL20300:
	str	r3, [sp, #32]
	str	r2, [sp, #36]
.LVL20301:
.L19331:
.LBB35712:
	mov	r0, r7
	mov	r1, r8
	ldr	r2, [r5, #3324]
	add	r9, r2, r10
.LVL20302:
.LBB35713:
	add	r3, r9, #20
	add	ip, r9, #36
.LVL20303:
.L19320:
	vldmia.32	r3!, {s15}
	vmov.f32	s14, s17
	vldr.32	s13, [r3, #12]
	vmla.f32	s14, s16, s15
	vmov.f32	s15, s18
	vmla.f32	s15, s16, s13
	cmp	r3, ip
	vstmia.32	r0!, {s14}
	vstmia.32	r1!, {s15}
	bne	.L19320
.LBE35713:
.LVL20304:
.LBB35714:
.LBI35714:
.LBB35715:
	vldr.32	s14, [r9, #20]
	vldr.32	s15, [r9, #32]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L19321
	vldr.32	s14, [r9, #24]
	vldr.32	s15, [r9, #28]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L19321
	vldr.32	s14, [r9, #36]
	vldr.32	s15, [r9, #40]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L19321
	vldr.32	s14, [r9, #44]
	vldr.32	s15, [r9, #48]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L19321
.LVL20305:
.LBE35715:
.LBE35714:
.LBB35716:
	vldr.32	s14, [sp, #64]
	vldr.32	s15, [sp, #52]
	vldr.32	s13, [sp, #76]
	vldr.32	s0, [sp, #48]
	vsub.f32	s20, s13, s14
	vsub.f32	s19, s15, s0
.LVL20306:
	vstr.32	s14, [sp, #12]	@ int
	bl	roundf
.LVL20307:
	vstr.32	s0, [sp, #20]	@ int
.LVL20308:
	vldr.32	s0, [sp, #12]
	bl	roundf
.LVL20309:
	vstr.32	s0, [sp, #16]	@ int
.LVL20310:
	vmov.f32	s0, s19
	bl	roundf
.LVL20311:
	vmov.f32	s15, s0
	vsub.f32	s13, s19, s15
	vldr.32	s21, .L19424+16
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s15, s19
	vmov.f32	s0, s20
	vstr.32	s15, [sp, #12]	@ int
.LVL20312:
	bl	roundf
.LVL20313:
	vsub.f32	s13, s20, s0
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s12, [sp, #20]	@ int
	vldr.32	s14, [sp, #16]	@ int
	vldr.32	s15, [sp, #12]	@ int
	vmovle.f32	s0, s20
.LVL20314:
	vadd.f32	s15, s12, s15
	vstr.32	s14, [sp, #68]
	vstr.32	s14, [sp, #64]
	vadd.f32	s14, s14, s0
	vstr.32	s12, [sp, #60]
	b	.L19425
.L19426:
	.align	2
.L19424:
	.word	-8388608
	.word	2139095040
	.word	0
	.word	1142947840
	.word	1008981770
	.word	2147418111
	.word	1065437102
	.word	1094713344
	.word	1103101952
	.word	1065353216
	.word	1056964608
	.word	1134559232
	.word	1131413504
.L19425:
	vstr.32	s12, [sp, #48]
	vstr.32	s15, [sp, #56]
	vstr.32	s15, [sp, #52]
	vstr.32	s14, [sp, #76]
	vstr.32	s14, [sp, #72]
.LVL20315:
.L19321:
.LBE35716:
	ldr	r1, [r9]
	cmp	r1, #-2147483648
	beq	.L19418
.LVL20316:
.LBB35717:
.LBI35717:
.LBB35718:
.LBE35718:
.LBE35717:
	ldr	r3, .L19424+20
.LBB35720:
.LBB35719:
	sub	r0, r1, #-2147483647
.LBE35719:
.LBE35720:
	cmp	r0, r3
	bls	.L19419
	cmp	r1, #0
	blt	.L19327
	add	r0, r6, #728
	bl	CtrTextures_acquire
.LVL20317:
	mov	r1, r0
.LVL20318:
.L19328:
	cmp	r1, #0
	beq	.L19325
	vldr.32	s15, [sp, #48]
	vldr.32	s14, [sp, #52]
	vsub.f32	s14, s14, s15
	vldr.32	s2, [r9, #12]
	vcmp.f32	s14, #0
	vldr.32	s0, [r9, #4]
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s15, s2, s0
	vdivne.f32	s15, s15, s14
.LVL20319:
	vldr.32	s14, .L19424+24
	vabs.f32	s15, s15
.LVL20320:
	vcmpe.f32	s15, s14
	vmrs	APSR_nzcv, FPSCR
	ldr	r2, [sp, #8]
	ldrb	ip, [r5, #466]	@ zero_extendqisi2
	add	r3, r2, #3408
	ldrsb	r0, [r3, #8]
	movgt	r3, #1
	movle	r3, #0
	cmp	ip, #0
	moveq	r3, #0
	andne	r3, r3, #1
	add	r3, r3, #1
.LVL20321:
	cmp	r0, r3
	beq	.L19330
	mov	r0, r6
	str	r1, [sp, #12]
	str	r3, [sp, #16]
	bl	flushBatch
.LVL20322:
	ldr	r2, [sp, #8]
	ldr	r3, [sp, #16]
	ldr	r1, [sp, #12]
	strb	r3, [r2, #3416]
	vldr.32	s0, [r9, #4]
	vldr.32	s2, [r9, #12]
.LVL20323:
.L19330:
	add	r2, r9, #52
	vldr.32	s3, [r9, #16]
	vldr.32	s1, [r9, #8]
	mov	r3, r8
	str	r2, [sp]
	mov	r0, r6
	mov	r2, r7
	bl	emitPageTiles
.LVL20324:
.L19325:
.LBE35712:
	add	fp, fp, #1
.LVL20325:
	cmp	r4, fp
	add	r10, r10, #72
	bne	.L19331
.LBE35727:
	ldr	r3, [sp, #32]
	ldr	r2, [sp, #36]
	mov	r0, r6
	str	r3, [sp, #16]
	str	r2, [sp, #12]
	bl	flushBatch
.LVL20326:
	mov	r1, #0
	ldr	r3, [sp, #8]
	ldr	r2, [sp, #24]
	strb	r1, [r3, #3416]
	ldr	r3, [sp, #16]
	strb	r2, [r3, #1616]
	ldr	r3, [sp, #28]
	ldr	r2, [sp, #12]
	strb	r3, [r2, #1464]
.LBE35741:
.LBE35747:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
.LVL20327:
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL20328:
.L19298:
.LBB35748:
.LBB35742:
	ldr	r2, [r5, #3500]
	cmp	r2, #60
	addle	r2, r2, #1
	strle	r2, [r5, #3500]
	ldrb	r2, [r5, #3480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L19303
	ldrb	r2, [r5, #469]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L19304
	add	r0, r6, #15232
	ldr	r1, [r6, #112]
	add	r0, r0, #32
	bl	CtrDlglinger_noHold
.LVL20329:
	cmp	r0, #0
	beq	.L19414
	ldr	r3, [r5, #3484]
	sub	r3, r3, #1
	cmp	r3, #0
	str	r3, [r5, #3484]
	ldrgt	r3, [r5, #3496]
	addgt	r3, r3, #1
	strgt	r3, [r5, #3496]
.LVL20330:
	bgt	.L19296
.LVL20331:
.L19414:
.LBB35728:
.LBB35729:
	ldr	r10, [r5, #440]
.L19304:
.LBE35729:
.LBE35728:
.LVL20332:
.LBB35737:
.LBI35728:
.LBB35736:
	mov	r3, #0
.LBB35730:
.LBB35731:
	mov	r2, #255
.LBE35731:
.LBE35730:
	strb	r3, [r5, #3480]
	strb	r3, [r5, #2932]
	strb	r3, [r5, #2956]
.LVL20333:
.LBB35733:
.LBI35730:
.LBB35732:
	mov	r1, #3
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL20334:
.LBE35732:
.LBE35733:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	sub	r3, r3, #1
	cmp	r3, #1
	bhi	.L19307
.LVL20335:
.LBB35734:
.LBI35734:
.LBB35735:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L19307
.LVL20336:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL20337:
.L19307:
.LBE35735:
.LBE35734:
	mov	r0, r6
	bl	applyBottomBacklight
.LVL20338:
.LBE35736:
.LBE35737:
.L19303:
.LBE35742:
.LBE35748:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L19296
.LBB35749:
.LBB35750:
	ldrb	r3, [r5, #2501]	@ zero_extendqisi2
.LBE35750:
.LBE35749:
	ldrb	r8, [r5, #2932]	@ zero_extendqisi2
.LVL20339:
.LBB35759:
.LBI35749:
.LBB35751:
	cmp	r3, #0
	beq	.L19420
	ldrb	r3, [r5, #2520]	@ zero_extendqisi2
.LBE35751:
.LBE35759:
	ldr	r7, [r9, #4]
.LBB35760:
.LBB35752:
	cmp	r3, #0
	add	r3, r6, #14784
.LBE35752:
.LBE35760:
	ldr	r4, [r9, #8]
.LBB35761:
.LBB35753:
	add	fp, r3, #8
.LVL20340:
	bne	.L19421
	cmp	r8, #0
	beq	.L19337
	add	r2, r6, #20480
	ldr	r2, [r2, #348]
	ldr	r1, [r5, #2952]
	sub	r2, r2, r1
	cmp	r2, #600
	bcc	.L19338
.L19337:
	vldr.32	s16, [r3, #8]
.LVL20341:
.L19336:
	vldr.32	s14, .L19424+28
	vldr.32	s11, [fp, #12]
	vldr.32	s17, [fp, #8]
	vldr.32	s15, .L19424+32
	vsub.f32	s13, s14, s16
	vldr.32	s12, [fp, #4]
	vadd.f32	s17, s17, s14
	vadd.f32	s15, s11, s15
	vadd.f32	s13, s13, s17
	vsub.f32	s15, s15, s12
	vldr.32	s1, .L19424+48
	vldr.32	s0, .L19424+44
	vsub.f32	s10, s12, s14
	vdiv.f32	s0, s0, s13
	vdiv.f32	s1, s1, s15
	vsub.f32	s16, s16, s14
.LVL20342:
	vstr.32	s10, [sp, #12]	@ int
.LVL20343:
	vadd.f32	s18, s11, s14
.LVL20344:
	bl	fminf
.LVL20345:
	vldr.32	s14, .L19424+36
.LVL20346:
	vcmpe.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s10, [sp, #12]	@ int
	bgt	.L19339
	vldr.32	s14, .L19424+40
	vcmpe.f32	s14, s0
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s14, s0
.L19339:
.LVL20347:
	cmp	r8, #0
	beq	.L19415
.LVL20348:
	add	r3, r5, #2928
	vldr.32	s15, [r3, #12]
	vcmpe.f32	s17, s15
	vmrs	APSR_nzcv, FPSCR
	bmi	.L19415
	add	r10, r6, #15232
	vldr.32	s6, .L19424+44
	vldr.32	s7, [r10, #4]
	vdiv.f32	s12, s6, s7
	vadd.f32	s9, s12, s15
	vcmpe.f32	s16, s9
	vmrs	APSR_nzcv, FPSCR
	bgt	.L19340
	vldr.32	s13, [r10]
	vcmpe.f32	s18, s13
	vmrs	APSR_nzcv, FPSCR
	bmi	.L19340
	vldr.32	s5, .L19424+48
	vdiv.f32	s11, s5, s7
	vadd.f32	s8, s11, s13
	vcmpe.f32	s10, s8
	vmrs	APSR_nzcv, FPSCR
	bgt	.L19340
.LVL20349:
	vcmpe.f32	s7, s14
	vmrs	APSR_nzcv, FPSCR
	ble	.L19342
	vdiv.f32	s12, s6, s14
	vdiv.f32	s11, s5, s14
	vstr.32	s14, [r10, #4]
.LVL20350:
	vadd.f32	s9, s15, s12
	vadd.f32	s8, s13, s11
.LVL20351:
.L19342:
	vcmpe.f32	s17, s9
	mov	r3, #45
	vmrs	APSR_nzcv, FPSCR
	str	r3, [r5, #2936]
.LVL20352:
	vsubgt.f32	s15, s17, s12
	addgt	r3, r5, #2928
	vstrgt.32	s15, [r3, #12]
.L19343:
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	addmi	r3, r5, #2928
	vmovmi.f32	s15, s16
	vstrmi.32	s16, [r3, #12]
.L19345:
	vcmpe.f32	s18, s8
	vmrs	APSR_nzcv, FPSCR
	vsubgt.f32	s13, s18, s11
	vstrgt.32	s13, [r10]
.LVL20353:
.L19347:
	vcmpe.f32	s10, s13
	vmrs	APSR_nzcv, FPSCR
	vstrmi.32	s10, [r10]
	vmovmi.f32	s13, s10
.L19349:
	vmov	s14, r7	@ int
.LVL20354:
	vcvt.f32.s32	s0, s14
	vmov	s14, r4	@ int
	vsub.f32	s0, s0, s12
	vcvt.f32.s32	s14, s14
	vcmpe.f32	s15, s0
	vsub.f32	s14, s14, s11
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s14
	vmovle.f32	s0, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s0, #0
	vmovle.f32	s16, s13
	vmovgt.f32	s16, s14
.LVL20355:
	vmrs	APSR_nzcv, FPSCR
	bmi	.L19363
	bl	floorf
.LVL20356:
	vmov.f32	s17, s0
.LVL20357:
.L19351:
	vcmpe.f32	s16, #0
	vmrs	APSR_nzcv, FPSCR
	bmi	.L19364
	vmov.f32	s0, s16
	bl	floorf
.LVL20358:
.L19352:
.LBE35753:
.LBE35761:
.LBB35762:
.LBB35763:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
.LBE35763:
.LBE35762:
.LBB35766:
.LBB35754:
	add	r3, r5, #2928
	vstr.32	s17, [r3, #12]
	vstr.32	s0, [r10]
.LBE35754:
.LBE35766:
.LVL20359:
.LBB35767:
.LBI35762:
.LBB35764:
	beq	.L19354
.LVL20360:
.L19353:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL20361:
.L19354:
.LBE35764:
.LBE35767:
	mov	r3, #0
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	cmp	r1, #0
	orrle	r8, r8, #1
.LVL20362:
	cmp	r8, #0
	beq	.L19296
.L19358:
	mov	r3, #1
	add	r2, r6, #15232
	lsl	r3, r3, r1
	vldr.32	s14, [r2, #4]
	vldr.32	s13, .L19427
	vmov	s15, r3	@ int
	vcmpe.f32	s14, s13
	vcvt.f32.s32	s15, s15
.LVL20363:
	add	r5, r5, #2928
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s14, s15, s14
.LVL20364:
	vldr.32	s0, [r5, #12]
	vldr.32	s5, .L19427+4
	vldr.32	s1, [r2]
	vldr.32	s3, .L19427+8
	vldr.32	s2, .L19427+12
	ldr	r2, .L19427+28
.LVL20365:
	add	ip, sp, #64
	ldm	r2, {r0, r1, r2, r3}
	vmov.f32	s4, s5
	stm	ip, {r0, r1, r2, r3}
	vdiv.f32	s1, s1, s15
	movmi	r3, #1
	vdiv.f32	s0, s0, s15
	vdiv.f32	s3, s3, s14
	vdiv.f32	s2, s2, s14
	mov	r2, ip
	mov	r0, r6
	movpl	r3, #0
	ldr	r1, [sp, #8]
	bl	blitApp
.LVL20366:
	b	.L19296
.LVL20367:
.L19312:
.LBB35768:
.LBB35743:
	vsub.f32	s10, s10, s8
	vldr.32	s15, .L19427+12
	vldr.32	s13, .L19427+16
	vmla.f32	s15, s10, s16
	vnmls.f32	s14, s15, s13
	vmov.f32	s0, s14
.LVL20368:
	bl	floorf
.LVL20369:
	vmov.f32	s17, s0
.LVL20370:
	b	.L19313
.LVL20371:
.L19419:
.LBB35738:
.LBB35726:
.LBB35721:
	ldr	r3, .L19427+32
	ldrb	r3, [r3, #993]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L19325
	mov	r3, #1
	ldr	r2, .L19427+32
	ldr	r0, .L19427+36
	strb	r3, [r2, #993]
	bl	logWarn
.LVL20372:
	b	.L19325
.L19327:
.LBE35721:
	sxth	r1, r1
	mov	r0, r6
	bl	surfaceSpritePage
.LVL20373:
	mov	r1, r0
	b	.L19328
.L19418:
.LVL20374:
.LBB35722:
.LBI35722:
.LBB35723:
	vldr.32	s3, .L19427+16
.LBE35723:
.LBE35722:
	add	r2, r9, #52
.LVL20375:
.LBB35725:
.LBB35724:
	add	r1, r6, #15808
	str	r2, [sp]
	mov	r3, r8
	mov	r2, r7
.LVL20376:
	mov	r0, r6
	vmov.f32	s2, s3
	vmov.f32	s1, s3
	vmov.f32	s0, s3
	add	r1, r1, #56
	bl	emitQuad
.LVL20377:
.LBE35724:
.LBE35725:
	b	.L19325
.LVL20378:
.L19417:
.LBE35726:
.LBE35738:
	add	r9, r5, #3488
	vldr.32	s14, [r9]
	vadd.f32	s13, s14, s19
	vcmpe.f32	s13, s15
	vmrs	APSR_nzcv, FPSCR
	ble	.L19422
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L19427+16
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL20379:
	vstr.32	s0, [r9]
	vsub.f32	s18, s0, s18
.LVL20380:
	b	.L19357
.LVL20381:
.L19409:
	vldr.32	s16, .L19427+16
	b	.L19308
.LVL20382:
.L19421:
.LBE35743:
.LBE35768:
.LBB35769:
.LBB35755:
	add	fp, r3, #28
.LVL20383:
	add	r3, r6, #20480
	ldr	r3, [r3, #348]
	str	r3, [r5, #2952]
	add	r3, r5, #2512
	vldr.32	s16, [r3, #12]
	b	.L19336
.LVL20384:
.L19422:
.LBE35755:
.LBE35769:
.LBB35770:
.LBB35744:
	vsub.f32	s18, s14, s0
.LVL20385:
	b	.L19357
.LVL20386:
.L19415:
	add	r10, r6, #15232
.L19340:
.LVL20387:
.LBE35744:
.LBE35770:
.LBB35771:
.LBB35756:
	mov	r3, #1
	vldr.32	s11, .L19427+12
	vldr.32	s15, .L19427+8
	strb	r3, [r5, #2932]
	vstr.32	s14, [r10, #4]
	vldr.32	s13, .L19427+20
	vdiv.f32	s12, s11, s14
	vdiv.f32	s11, s15, s14
	vldr.32	s15, [fp]
	vsub.f32	s15, s15, s13
	add	r3, r5, #2928
	vstr.32	s15, [r3, #12]
	vldr.32	s8, .L19427+24
	vldr.32	s13, [fp, #4]
	vsub.f32	s13, s13, s8
	vadd.f32	s9, s15, s12
	vstr.32	s13, [r10]
	vadd.f32	s8, s13, s11
	b	.L19342
.LVL20388:
.L19420:
	cmp	r8, #0
	beq	.L19333
	ldr	r2, [r5, #2936]
	sub	r2, r2, #1
	cmp	r2, #0
	str	r2, [r5, #2936]
.LVL20389:
	strble	r3, [r5, #2932]
	ble	.L19333
.L19334:
.LVL20390:
.LBE35756:
.LBE35771:
.LBB35772:
.LBB35765:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L19353
.LVL20391:
.LBE35765:
.LBE35772:
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	b	.L19358
.LVL20392:
.L19333:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
	cmp	r3, #1
	bls	.L19423
	ldr	r3, [r5, #2968]
	add	r3, r3, #1
	str	r3, [r5, #2968]
	b	.L19296
.LVL20393:
.L19364:
.LBB35773:
.LBB35757:
	vldr.32	s0, .L19427+4
	b	.L19352
.LVL20394:
.L19363:
	vldr.32	s17, .L19427+4
.LVL20395:
	b	.L19351
.LVL20396:
.L19423:
.LBE35757:
.LBE35773:
.LBB35774:
.LBI35774:
.LBB35775:
	add	r2, r6, #16384
	ldrb	r2, [r2, #3580]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L19356
.LVL20397:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL20398:
.LBE35775:
.LBE35774:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
.LVL20399:
.L19356:
	ldr	r2, [r5, #2964]
	add	r3, r3, #1
	add	r2, r2, #1
	strb	r3, [r5, #2956]
	str	r2, [r5, #2964]
	b	.L19296
.LVL20400:
.L19338:
.LBB35776:
.LBB35758:
	mov	r3, #45
	str	r3, [r5, #2936]
	b	.L19334
.L19428:
	.align	2
.L19427:
	.word	1065353216
	.word	0
	.word	1131413504
	.word	1134559232
	.word	1056964608
	.word	1113587712
	.word	1105199104
	.word	.LANCHOR5+1208
	.word	.LANCHOR30
	.word	.LC449
.LBE35758:
.LBE35776:
.LFE1079:
	.size	presentBottom, .-presentBottom
@@ o3ds helper
presentBottom:
.LVL20273:
.LFB1079:
	@ args = 0, pretend = 0, frame = 72
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10}
	add	r5, r0, #12288
	ldr	r10, [r5, #440]
	sub	sp, sp, #84
	cmp	r10, #0
	beq	.L19579
	ldrb	r4, [r5, #3560]	@ zero_extendqisi2
	cmp	r4, #0
	beq	.L19699
.LVL20274:
.L19579:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL20275:
.L19699:
	str	r2, [sp, #8]
.LBB35397:
.LBB35398:
	ldrb	r2, [r5, #3204]	@ zero_extendqisi2
.LVL20276:
	mov	r9, r1
	cmp	r2, #0
	mov	r6, r0
.LBE35398:
.LBE35397:
.LVL20277:
.LBB35447:
.LBI35397:
.LBB35441:
	beq	.L19581
.LVL20278:
	ldr	r0, [r5, #3324]
.LVL20279:
	cmp	r0, #0
	strbeq	r0, [r5, #3204]
	beq	.L19581
	ldr	fp, [r0, #-16]
.LVL20280:
.LBE35441:
.LBE35447:
	vldr.32	s7, [r1, #4]	@ int
.LBB35448:
.LBB35442:
.LBB35399:
	cmp	fp, #0
.LBE35399:
.LBE35442:
.LBE35448:
	vldr.32	s6, [r1, #8]	@ int
.LBB35449:
.LBB35443:
	strb	r4, [r5, #3204]
.LBB35401:
.LVL20281:
	ble	.L19581
.LBE35401:
	vldr.32	s11, .L19707
	vldr.32	s18, .L19707+4
	vmov.f32	s8, s11
	vmov.f32	s10, s18
	add	r0, r0, #20
	add	r8, sp, #64
	add	r7, sp, #48
.LVL20282:
.L19583:
.LBB35402:
.LBB35400:
	add	r1, r0, #16
	stm	sp, {r7, r8}
	add	r3, sp, #44
	add	r2, sp, #40
	bl	recOpBounds
.LVL20283:
	vldr.32	s12, [sp, #40]
.LVL20284:
	vldr.32	s13, [sp, #44]
	vcmpe.f32	s12, s10
	vldr.32	s14, [sp, #48]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s18
	vldr.32	s15, [sp, #64]
	vmovle.f32	s10, s12
.LVL20285:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s8, s14
	vmovle.f32	s18, s13
.LVL20286:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s15
	vmovle.f32	s8, s14
.LVL20287:
	vmrs	APSR_nzcv, FPSCR
.LBE35400:
	add	r4, r4, #1
.LVL20288:
	vmovle.f32	s11, s15
.LVL20289:
	cmp	fp, r4
	add	r0, r0, #72
	bne	.L19583
.LBE35402:
.LVL20290:
	vldr.32	s13, .L19707+8
	vcmpe.f32	s10, #0
	vcvt.f32.s32	s15, s7
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s18, s13
	vcvt.f32.s32	s14, s6
	vmovle.f32	s10, s13
.LVL20291:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s8
	vmovle.f32	s18, s13
.LVL20292:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s11
	vmovle.f32	s8, s15
.LVL20293:
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s11, s14
.LVL20294:
	vcmpe.f32	s18, s11
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s10, s8
	movge	r2, #1
	movlt	r2, #0
	vmrs	APSR_nzcv, FPSCR
	orrge	r2, r2, #1
	cmp	r2, #0
	bne	.L19581
.LVL20295:
	vsub.f32	s14, s8, s10
	vldr.32	s13, .L19707+12
	vcmpe.f32	s14, s13
	vmrs	APSR_nzcv, FPSCR
	ble	.L19692
	vldr.32	s13, .L19707+44
	vdiv.f32	s16, s13, s14
.LVL20296:
.L19591:
	vsub.f32	s11, s11, s18
.LVL20297:
	vldr.32	s14, .L19707+48
	vmul.f32	s13, s11, s16
	vcmpe.f32	s13, s14
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s19, s13
	vdivgt.f32	s16, s14, s11
.LVL20298:
	vmulgt.f32	s19, s11, s16
.L19593:
	vldr.32	s13, .L19707+44
	vmov.f32	s0, s13
	vldr.32	s14, .L19707+40
	vmls.f32	s0, s15, s16
	vmul.f32	s0, s0, s14
	vstr.32	s8, [sp, #12]	@ int
	vstr.32	s10, [sp, #8]	@ int
.LVL20299:
	vstr.32	s13, [sp, #16]	@ int
	bl	floorf
.LVL20300:
	vldr.32	s10, [sp, #8]	@ int
	vmul.f32	s14, s10, s16
	vadd.f32	s15, s0, s14
	vcmpe.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s17, s0
.LVL20301:
	vldr.32	s8, [sp, #12]	@ int
	bmi	.L19595
	vmov.f32	s15, s0
	vldr.32	s13, [sp, #16]	@ int
	vmla.f32	s15, s8, s16
	vcmpe.f32	s15, s13
	vmrs	APSR_nzcv, FPSCR
	bgt	.L19595
.LVL20302:
.L19596:
	vmul.f32	s0, s18, s16
	bl	floorf
.LVL20303:
	ldrb	r9, [r5, #3480]	@ zero_extendqisi2
.LVL20304:
	vmov.f32	s18, s0
.LVL20305:
	cmp	r9, #0
	vldr.32	s15, .L19707+48
	bne	.L19700
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L19707+40
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL20306:
.LBB35403:
.LBB35404:
	mov	r2, #1
	mov	r3, #2
.LBE35404:
.LBE35403:
	add	r1, r5, #3488
	vstr.32	s0, [r1]
.LBB35407:
.LBB35405:
	mov	r0, r6
	strb	r2, [r5, #3480]
	strb	r9, [r5, #2932]
	strb	r3, [r5, #2956]
.LBE35405:
.LBE35407:
	vsub.f32	s18, s0, s18
.LVL20307:
.LBB35408:
.LBI35403:
.LBB35406:
	bl	applyBottomBacklight
.LVL20308:
.LBE35406:
.LBE35408:
	ldr	r10, [r5, #440]
.L19640:
	ldr	r2, [r5, #3500]
	sub	r1, r2, #1
	cmp	r1, #59
	bhi	.L19600
	ldr	r1, [r5, #3552]
	cmp	r1, #11
	addle	r0, r1, #3936
	addle	r0, r0, #12
	addle	r1, r1, #1
	strle	r1, [r5, #3552]
	strle	r2, [r6, r0, lsl #2]
	ldr	r1, [r5, #3556]
	cmp	r1, r2
	movlt	r1, r2
	str	r1, [r5, #3556]
.L19600:
	mov	r2, #18
	mov	r3, #0
	str	r2, [r5, #3484]
	ldr	r2, [r5, #3492]
	str	r3, [r5, #3500]
	add	r2, r2, #1
	str	r2, [r5, #3492]
.LVL20309:
.LBB35409:
.LBI35409:
.LBB35410:
	mov	r1, #3
	mov	r2, #255
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL20310:
.LBE35410:
.LBE35409:
.LBB35411:
.LBI35411:
.LBB35412:
	add	r3, r6, #16384
	str	r3, [sp, #8]
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L19602
.LVL20311:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL20312:
.L19602:
.LBE35412:
.LBE35411:
	mov	r0, r6
	bl	copyState
.LVL20313:
	mov	r0, r6
	bl	screenProjection
.LVL20314:
	mov	r9, #1
	mov	r3, #7
	mov	r1, #0
	mov	r2, #6
	mov	r0, r1
	str	r3, [sp, #4]
	str	r9, [sp]
	bl	C3D_AlphaBlend
.LVL20315:
	mov	r1, #0
	mov	r10, r1
.LBB35413:
	mov	fp, r10
.LVL20316:
.LBE35413:
	add	r3, r6, #20480
	ldrb	ip, [r3, #1616]	@ zero_extendqisi2
	add	r2, r6, #24576
	add	r0, r6, #28672
	str	ip, [sp, #24]
.LVL20317:
	ldrb	ip, [r2, #1464]	@ zero_extendqisi2
	strb	r1, [r3, #1616]
	strb	r1, [r2, #1464]
	str	r1, [r0, #544]
	ldr	r1, [sp, #8]
	str	ip, [sp, #28]
.LVL20318:
	strb	r9, [r1, #3416]
.LBB35429:
.LVL20319:
	str	r3, [sp, #32]
	str	r2, [sp, #36]
.LVL20320:
.L19614:
.LBB35414:
	mov	r0, r7
	mov	r1, r8
	ldr	r2, [r5, #3324]
	add	r9, r2, r10
.LVL20321:
.LBB35415:
	add	r3, r9, #20
	add	ip, r9, #36
.LVL20322:
.L19603:
	vldmia.32	r3!, {s15}
	vmov.f32	s14, s17
	vldr.32	s13, [r3, #12]
	vmla.f32	s14, s16, s15
	vmov.f32	s15, s18
	vmla.f32	s15, s16, s13
	cmp	r3, ip
	vstmia.32	r0!, {s14}
	vstmia.32	r1!, {s15}
	bne	.L19603
.LBE35415:
.LVL20323:
.LBB35416:
.LBI35416:
.LBB35417:
	vldr.32	s14, [r9, #20]
	vldr.32	s15, [r9, #32]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L19604
	vldr.32	s14, [r9, #24]
	vldr.32	s15, [r9, #28]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L19604
	vldr.32	s14, [r9, #36]
	vldr.32	s15, [r9, #40]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L19604
	vldr.32	s14, [r9, #44]
	vldr.32	s15, [r9, #48]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L19604
.LVL20324:
.LBE35417:
.LBE35416:
.LBB35418:
	vldr.32	s14, [sp, #64]
	vldr.32	s15, [sp, #52]
	vldr.32	s13, [sp, #76]
	vldr.32	s0, [sp, #48]
	vsub.f32	s20, s13, s14
	vsub.f32	s19, s15, s0
.LVL20325:
	vstr.32	s14, [sp, #12]	@ int
	bl	roundf
.LVL20326:
	vstr.32	s0, [sp, #20]	@ int
.LVL20327:
	vldr.32	s0, [sp, #12]
	bl	roundf
.LVL20328:
	vstr.32	s0, [sp, #16]	@ int
.LVL20329:
	vmov.f32	s0, s19
	bl	roundf
.LVL20330:
	vmov.f32	s15, s0
	vsub.f32	s13, s19, s15
	vldr.32	s21, .L19707+16
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s15, s19
	vmov.f32	s0, s20
	vstr.32	s15, [sp, #12]	@ int
.LVL20331:
	bl	roundf
.LVL20332:
	vsub.f32	s13, s20, s0
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s12, [sp, #20]	@ int
	vldr.32	s14, [sp, #16]	@ int
	vldr.32	s15, [sp, #12]	@ int
	vmovle.f32	s0, s20
.LVL20333:
	vadd.f32	s15, s12, s15
	vstr.32	s14, [sp, #68]
	vstr.32	s14, [sp, #64]
	vadd.f32	s14, s14, s0
	vstr.32	s12, [sp, #60]
	b	.L19708
.L19709:
	.align	2
.L19707:
	.word	-8388608
	.word	2139095040
	.word	0
	.word	1142947840
	.word	1008981770
	.word	2147418111
	.word	1065437102
	.word	1094713344
	.word	1103101952
	.word	1065353216
	.word	1056964608
	.word	1134559232
	.word	1131413504
.L19708:
	vstr.32	s12, [sp, #48]
	vstr.32	s15, [sp, #56]
	vstr.32	s15, [sp, #52]
	vstr.32	s14, [sp, #76]
	vstr.32	s14, [sp, #72]
.LVL20334:
.L19604:
.LBE35418:
	ldr	r1, [r9]
	cmp	r1, #-2147483648
	beq	.L19701
.LVL20335:
.LBB35419:
.LBI35419:
.LBB35420:
.LBE35420:
.LBE35419:
	ldr	r3, .L19707+20
.LBB35422:
.LBB35421:
	sub	r0, r1, #-2147483647
.LBE35421:
.LBE35422:
	cmp	r0, r3
	bls	.L19702
	cmp	r1, #0
	blt	.L19610
	add	r0, r6, #728
	bl	CtrTextures_acquire
.LVL20336:
	mov	r1, r0
.LVL20337:
.L19611:
	cmp	r1, #0
	beq	.L19608
	vldr.32	s15, [sp, #48]
	vldr.32	s14, [sp, #52]
	vsub.f32	s14, s14, s15
	vldr.32	s2, [r9, #12]
	vcmp.f32	s14, #0
	vldr.32	s0, [r9, #4]
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s15, s2, s0
	vdivne.f32	s15, s15, s14
.LVL20338:
	vldr.32	s14, .L19707+24
	vabs.f32	s15, s15
.LVL20339:
	vcmpe.f32	s15, s14
	vmrs	APSR_nzcv, FPSCR
	ldr	r2, [sp, #8]
	ldrb	ip, [r5, #466]	@ zero_extendqisi2
	add	r3, r2, #3408
	ldrsb	r0, [r3, #8]
	movgt	r3, #1
	movle	r3, #0
	cmp	ip, #0
	moveq	r3, #0
	andne	r3, r3, #1
	add	r3, r3, #1
.LVL20340:
	cmp	r0, r3
	beq	.L19613
	mov	r0, r6
	str	r1, [sp, #12]
	str	r3, [sp, #16]
	bl	flushBatch
.LVL20341:
	ldr	r2, [sp, #8]
	ldr	r3, [sp, #16]
	ldr	r1, [sp, #12]
	strb	r3, [r2, #3416]
	vldr.32	s0, [r9, #4]
	vldr.32	s2, [r9, #12]
.LVL20342:
.L19613:
	add	r2, r9, #52
	vldr.32	s3, [r9, #16]
	vldr.32	s1, [r9, #8]
	mov	r3, r8
	str	r2, [sp]
	mov	r0, r6
	mov	r2, r7
	bl	emitPageTiles
.LVL20343:
.L19608:
.LBE35414:
	add	fp, fp, #1
.LVL20344:
	cmp	r4, fp
	add	r10, r10, #72
	bne	.L19614
.LBE35429:
	ldr	r3, [sp, #32]
	ldr	r2, [sp, #36]
	mov	r0, r6
	str	r3, [sp, #16]
	str	r2, [sp, #12]
	bl	flushBatch
.LVL20345:
	mov	r1, #0
	ldr	r3, [sp, #8]
	ldr	r2, [sp, #24]
	strb	r1, [r3, #3416]
	ldr	r3, [sp, #16]
	strb	r2, [r3, #1616]
	ldr	r3, [sp, #28]
	ldr	r2, [sp, #12]
	strb	r3, [r2, #1464]
.LBE35443:
.LBE35449:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
.LVL20346:
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL20347:
.L19581:
.LBB35450:
.LBB35444:
	ldr	r2, [r5, #3500]
	cmp	r2, #60
	addle	r2, r2, #1
	strle	r2, [r5, #3500]
	ldrb	r2, [r5, #3480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L19586
	ldrb	r2, [r5, #469]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L19587
	add	r0, r6, #15232
	ldr	r1, [r6, #112]
	add	r0, r0, #32
	bl	CtrDlglinger_noHold
.LVL20348:
	cmp	r0, #0
	beq	.L19697
	ldr	r3, [r5, #3484]
	sub	r3, r3, #1
	cmp	r3, #0
	str	r3, [r5, #3484]
	ldrgt	r3, [r5, #3496]
	addgt	r3, r3, #1
	strgt	r3, [r5, #3496]
.LVL20349:
	bgt	.L19579
.LVL20350:
.L19697:
.LBB35430:
.LBB35431:
	ldr	r10, [r5, #440]
.L19587:
.LBE35431:
.LBE35430:
.LVL20351:
.LBB35439:
.LBI35430:
.LBB35438:
	mov	r3, #0
.LBB35432:
.LBB35433:
	mov	r2, #255
.LBE35433:
.LBE35432:
	strb	r3, [r5, #3480]
	strb	r3, [r5, #2932]
	strb	r3, [r5, #2956]
.LVL20352:
.LBB35435:
.LBI35432:
.LBB35434:
	mov	r1, #3
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL20353:
.LBE35434:
.LBE35435:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	sub	r3, r3, #1
	cmp	r3, #1
	bhi	.L19590
.LVL20354:
.LBB35436:
.LBI35436:
.LBB35437:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L19590
.LVL20355:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL20356:
.L19590:
.LBE35437:
.LBE35436:
	mov	r0, r6
	bl	applyBottomBacklight
.LVL20357:
.LBE35438:
.LBE35439:
.L19586:
.LBE35444:
.LBE35450:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L19579
.LBB35451:
.LBB35452:
	ldrb	r3, [r5, #2501]	@ zero_extendqisi2
.LBE35452:
.LBE35451:
	ldrb	r8, [r5, #2932]	@ zero_extendqisi2
.LVL20358:
.LBB35461:
.LBI35451:
.LBB35453:
	cmp	r3, #0
	beq	.L19703
	ldrb	r3, [r5, #2520]	@ zero_extendqisi2
.LBE35453:
.LBE35461:
	ldr	r7, [r9, #4]
.LBB35462:
.LBB35454:
	cmp	r3, #0
	add	r3, r6, #14784
.LBE35454:
.LBE35462:
	ldr	r4, [r9, #8]
.LBB35463:
.LBB35455:
	add	fp, r3, #8
.LVL20359:
	bne	.L19704
	cmp	r8, #0
	beq	.L19620
	add	r2, r6, #20480
	ldr	r2, [r2, #348]
	ldr	r1, [r5, #2952]
	sub	r2, r2, r1
	cmp	r2, #600
	bcc	.L19621
.L19620:
	vldr.32	s16, [r3, #8]
.LVL20360:
.L19619:
	vldr.32	s14, .L19707+28
	vldr.32	s11, [fp, #12]
	vldr.32	s17, [fp, #8]
	vldr.32	s15, .L19707+32
	vsub.f32	s13, s14, s16
	vldr.32	s12, [fp, #4]
	vadd.f32	s17, s17, s14
	vadd.f32	s15, s11, s15
	vadd.f32	s13, s13, s17
	vsub.f32	s15, s15, s12
	vldr.32	s1, .L19707+48
	vldr.32	s0, .L19707+44
	vsub.f32	s10, s12, s14
	vdiv.f32	s0, s0, s13
	vdiv.f32	s1, s1, s15
	vsub.f32	s16, s16, s14
.LVL20361:
	vstr.32	s10, [sp, #12]	@ int
.LVL20362:
	vadd.f32	s18, s11, s14
.LVL20363:
	bl	fminf
.LVL20364:
	vldr.32	s14, .L19707+36
.LVL20365:
	vcmpe.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s10, [sp, #12]	@ int
	bgt	.L19622
	vldr.32	s14, .L19707+40
	vcmpe.f32	s14, s0
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s14, s0
.L19622:
.LVL20366:
	cmp	r8, #0
	beq	.L19698
.LVL20367:
	add	r3, r5, #2928
	vldr.32	s15, [r3, #12]
	vcmpe.f32	s17, s15
	vmrs	APSR_nzcv, FPSCR
	bmi	.L19698
	add	r10, r6, #15232
	vldr.32	s6, .L19707+44
	vldr.32	s7, [r10, #4]
	vdiv.f32	s12, s6, s7
	vadd.f32	s9, s12, s15
	vcmpe.f32	s16, s9
	vmrs	APSR_nzcv, FPSCR
	bgt	.L19623
	vldr.32	s13, [r10]
	vcmpe.f32	s18, s13
	vmrs	APSR_nzcv, FPSCR
	bmi	.L19623
	vldr.32	s5, .L19707+48
	vdiv.f32	s11, s5, s7
	vadd.f32	s8, s11, s13
	vcmpe.f32	s10, s8
	vmrs	APSR_nzcv, FPSCR
	bgt	.L19623
.LVL20368:
	vcmpe.f32	s7, s14
	vmrs	APSR_nzcv, FPSCR
	ble	.L19625
	vdiv.f32	s12, s6, s14
	vdiv.f32	s11, s5, s14
	vstr.32	s14, [r10, #4]
.LVL20369:
	vadd.f32	s9, s15, s12
	vadd.f32	s8, s13, s11
.LVL20370:
.L19625:
	vcmpe.f32	s17, s9
	mov	r3, #45
	vmrs	APSR_nzcv, FPSCR
	str	r3, [r5, #2936]
.LVL20371:
	vsubgt.f32	s15, s17, s12
	addgt	r3, r5, #2928
	vstrgt.32	s15, [r3, #12]
.L19626:
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	addmi	r3, r5, #2928
	vmovmi.f32	s15, s16
	vstrmi.32	s16, [r3, #12]
.L19628:
	vcmpe.f32	s18, s8
	vmrs	APSR_nzcv, FPSCR
	vsubgt.f32	s13, s18, s11
	vstrgt.32	s13, [r10]
.LVL20372:
.L19630:
	vcmpe.f32	s10, s13
	vmrs	APSR_nzcv, FPSCR
	vstrmi.32	s10, [r10]
	vmovmi.f32	s13, s10
.L19632:
	vmov	s14, r7	@ int
.LVL20373:
	vcvt.f32.s32	s0, s14
	vmov	s14, r4	@ int
	vsub.f32	s0, s0, s12
	vcvt.f32.s32	s14, s14
	vcmpe.f32	s15, s0
	vsub.f32	s14, s14, s11
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s14
	vmovle.f32	s0, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s0, #0
	vmovle.f32	s16, s13
	vmovgt.f32	s16, s14
.LVL20374:
	vmrs	APSR_nzcv, FPSCR
	bmi	.L19646
	bl	floorf
.LVL20375:
	vmov.f32	s17, s0
.LVL20376:
.L19634:
	vcmpe.f32	s16, #0
	vmrs	APSR_nzcv, FPSCR
	bmi	.L19647
	vmov.f32	s0, s16
	bl	floorf
.LVL20377:
.L19635:
.LBE35455:
.LBE35463:
.LBB35464:
.LBB35465:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
.LBE35465:
.LBE35464:
.LBB35468:
.LBB35456:
	add	r3, r5, #2928
	vstr.32	s17, [r3, #12]
	vstr.32	s0, [r10]
.LBE35456:
.LBE35468:
.LVL20378:
.LBB35469:
.LBI35464:
.LBB35466:
	beq	.L19637
.LVL20379:
.L19636:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL20380:
.L19637:
.LBE35466:
.LBE35469:
	mov	r3, #0
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	cmp	r1, #0
	orrle	r8, r8, #1
.LVL20381:
	cmp	r8, #0
	beq	.L19579
.L19641:
	mov	r3, #1
	add	r2, r6, #15232
	lsl	r3, r3, r1
	vldr.32	s14, [r2, #4]
	vldr.32	s13, .L19710
	vmov	s15, r3	@ int
	vcmpe.f32	s14, s13
	vcvt.f32.s32	s15, s15
.LVL20382:
	add	r5, r5, #2928
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s14, s15, s14
.LVL20383:
	vldr.32	s0, [r5, #12]
	vldr.32	s5, .L19710+4
	vldr.32	s1, [r2]
	vldr.32	s3, .L19710+8
	vldr.32	s2, .L19710+12
	ldr	r2, .L19710+28
.LVL20384:
	add	ip, sp, #64
	ldm	r2, {r0, r1, r2, r3}
	vmov.f32	s4, s5
	stm	ip, {r0, r1, r2, r3}
	vdiv.f32	s1, s1, s15
	movmi	r3, #1
	vdiv.f32	s0, s0, s15
	vdiv.f32	s3, s3, s14
	vdiv.f32	s2, s2, s14
	mov	r2, ip
	mov	r0, r6
	movpl	r3, #0
	ldr	r1, [sp, #8]
	bl	blitApp
.LVL20385:
	b	.L19579
.LVL20386:
.L19595:
.LBB35470:
.LBB35445:
	vsub.f32	s10, s10, s8
	vldr.32	s15, .L19710+12
	vldr.32	s13, .L19710+16
	vmla.f32	s15, s10, s16
	vnmls.f32	s14, s15, s13
	vmov.f32	s0, s14
.LVL20387:
	bl	floorf
.LVL20388:
	vmov.f32	s17, s0
.LVL20389:
	b	.L19596
.LVL20390:
.L19702:
.LBB35440:
.LBB35428:
.LBB35423:
	ldr	r3, .L19710+32
	ldrb	r3, [r3]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L19608
	mov	r3, #1
	ldr	r2, .L19710+32
	ldr	r0, .L19710+36
	strb	r3, [r2]
	bl	logWarn
.LVL20391:
	b	.L19608
.L19610:
.LBE35423:
	sxth	r1, r1
	mov	r0, r6
	bl	surfaceSpritePage
.LVL20392:
	mov	r1, r0
	b	.L19611
.L19701:
.LVL20393:
.LBB35424:
.LBI35424:
.LBB35425:
	vldr.32	s3, .L19710+16
.LBE35425:
.LBE35424:
	add	r2, r9, #52
.LVL20394:
.LBB35427:
.LBB35426:
	add	r1, r6, #15808
	str	r2, [sp]
	mov	r3, r8
	mov	r2, r7
.LVL20395:
	mov	r0, r6
	vmov.f32	s2, s3
	vmov.f32	s1, s3
	vmov.f32	s0, s3
	add	r1, r1, #56
	bl	emitQuad
.LVL20396:
.LBE35426:
.LBE35427:
	b	.L19608
.LVL20397:
.L19700:
.LBE35428:
.LBE35440:
	add	r9, r5, #3488
	vldr.32	s14, [r9]
	vadd.f32	s13, s14, s19
	vcmpe.f32	s13, s15
	vmrs	APSR_nzcv, FPSCR
	ble	.L19705
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L19710+16
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL20398:
	vstr.32	s0, [r9]
	vsub.f32	s18, s0, s18
.LVL20399:
	b	.L19640
.LVL20400:
.L19692:
	vldr.32	s16, .L19710+16
	b	.L19591
.LVL20401:
.L19704:
.LBE35445:
.LBE35470:
.LBB35471:
.LBB35457:
	add	fp, r3, #28
.LVL20402:
	add	r3, r6, #20480
	ldr	r3, [r3, #348]
	str	r3, [r5, #2952]
	add	r3, r5, #2512
	vldr.32	s16, [r3, #12]
	b	.L19619
.LVL20403:
.L19705:
.LBE35457:
.LBE35471:
.LBB35472:
.LBB35446:
	vsub.f32	s18, s14, s0
.LVL20404:
	b	.L19640
.LVL20405:
.L19698:
	add	r10, r6, #15232
.L19623:
.LVL20406:
.LBE35446:
.LBE35472:
.LBB35473:
.LBB35458:
	mov	r3, #1
	vldr.32	s11, .L19710+12
	vldr.32	s15, .L19710+8
	strb	r3, [r5, #2932]
	vstr.32	s14, [r10, #4]
	vldr.32	s13, .L19710+20
	vdiv.f32	s12, s11, s14
	vdiv.f32	s11, s15, s14
	vldr.32	s15, [fp]
	vsub.f32	s15, s15, s13
	add	r3, r5, #2928
	vstr.32	s15, [r3, #12]
	vldr.32	s8, .L19710+24
	vldr.32	s13, [fp, #4]
	vsub.f32	s13, s13, s8
	vadd.f32	s9, s15, s12
	vstr.32	s13, [r10]
	vadd.f32	s8, s13, s11
	b	.L19625
.LVL20407:
.L19703:
	cmp	r8, #0
	beq	.L19616
	ldr	r2, [r5, #2936]
	sub	r2, r2, #1
	cmp	r2, #0
	str	r2, [r5, #2936]
.LVL20408:
	strble	r3, [r5, #2932]
	ble	.L19616
.L19617:
.LVL20409:
.LBE35458:
.LBE35473:
.LBB35474:
.LBB35467:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L19636
.LVL20410:
.LBE35467:
.LBE35474:
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	b	.L19641
.LVL20411:
.L19616:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
	cmp	r3, #1
	bls	.L19706
	ldr	r3, [r5, #2968]
	add	r3, r3, #1
	str	r3, [r5, #2968]
	b	.L19579
.LVL20412:
.L19647:
.LBB35475:
.LBB35459:
	vldr.32	s0, .L19710+4
	b	.L19635
.LVL20413:
.L19646:
	vldr.32	s17, .L19710+4
.LVL20414:
	b	.L19634
.LVL20415:
.L19706:
.LBE35459:
.LBE35475:
.LBB35476:
.LBI35476:
.LBB35477:
	add	r2, r6, #16384
	ldrb	r2, [r2, #3580]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L19639
.LVL20416:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL20417:
.LBE35477:
.LBE35476:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
.LVL20418:
.L19639:
	ldr	r2, [r5, #2964]
	add	r3, r3, #1
	add	r2, r2, #1
	strb	r3, [r5, #2956]
	str	r2, [r5, #2964]
	b	.L19579
.LVL20419:
.L19621:
.LBB35478:
.LBB35460:
	mov	r3, #45
	str	r3, [r5, #2936]
	b	.L19617
.L19711:
	.align	2
.L19710:
	.word	1065353216
	.word	0
	.word	1131413504
	.word	1134559232
	.word	1056964608
	.word	1113587712
	.word	1105199104
	.word	.LC10
	.word	logged_.89
	.word	.LC449
.LBE35460:
.LBE35478:
.LFE1079:
	.size	presentBottom, .-presentBottom
@@ o3ds helperdefs
	.section	.rodata
	.align	2
.LC10:
	.word	0
	.word	0
	.word	1134559232
	.word	1131413504
	.bss
	.align	2
logged_.89:
	.space	1
	.size	logged_.89, 1
	.section	.rodata.str1.4
	.align	2
.LC449:
	.ascii	"Renderer: dialogue drew a surface, left off the bot"
	.ascii	"tom screen\012\000"
