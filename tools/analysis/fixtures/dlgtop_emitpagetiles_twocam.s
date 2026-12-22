@@ o3ds ordinary
emitPageTiles:
.LVL18592:
.LFB558:
	@ args = 4, pretend = 0, frame = 416
	@ frame_needed = 0, uses_anonymous_args = 0
	vldr.32	s15, [r1, #12]	@ int
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11, d12, d13, d14, d15}
	vcvt.f32.s32	s21, s15
	vldr.32	s15, [r1, #16]	@ int
	mov	r10, r3
	ldr	r3, [r0, #736]
.LVL18593:
	sub	sp, sp, #436
	cmp	r3, r1
	mov	r9, r1
	vmov.f32	s25, s0
	vmov.f32	s16, s1
	vmov.f32	s24, s2
	vmov.f32	s29, s3
	mov	fp, r2
	vcvt.f32.s32	s28, s15
	str	r0, [sp, #20]
	bhi	.L18017
	ldr	r2, [r0, #740]
.LVL18594:
	add	r2, r2, r2, lsl #2
	add	r2, r2, r2, lsl #2
	add	r2, r3, r2, lsl #2
	cmp	r1, r2
	bcc	.L18018
.L18017:
.LBB33534:
.LBB33535:
	mov	r3, #0
.LBE33535:
.LBE33534:
	ldr	lr, [r9, #20]
	mvn	r8, #0
.LVL18595:
	cmp	lr, #1
.LBB33542:
.LBB33536:
	str	r3, [sp, #24]
.LBE33536:
.LBE33542:
	beq	.L18098
.LVL18596:
.L18025:
	vsub.f32	s27, s24, s25
.LVL18597:
	vsub.f32	s18, s29, s16
.LVL18598:
	vcmp.f32	s27, #0
	vmrs	APSR_nzcv, FPSCR
	vcmp.f32	s18, #0
	moveq	r3, #1
	movne	r3, #0
	vmrs	APSR_nzcv, FPSCR
	orreq	r3, r3, #1
	cmp	r3, #0
	bne	.L18016
	vcmpe.f32	s24, s25
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s29, s16
	vmovle.f32	s26, s25
	vmovgt.f32	s26, s24
	vldr.32	s15, .L18110
	vmovgt.f32	s24, s25
.LVL18599:
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s13, s26, s15
	vmovle.f32	s9, s29
	vmovgt.f32	s9, s16
.LVL18600:
	vdiv.f32	s14, s24, s21
	vmovle.f32	s29, s16
.LVL18601:
	vdiv.f32	s12, s13, s21
	vsub.f32	s15, s29, s15
	vcvt.s32.f32	s14, s14
	vdiv.f32	s13, s9, s28
	vstr.32	s14, [sp, #64]	@ int
	vdiv.f32	s14, s15, s28
	vcvt.s32.f32	s15, s12
	vstr.32	s15, [sp, #32]	@ int
.LVL18602:
	vcvt.s32.f32	s15, s13
.LVL18603:
	ldr	r3, [sp, #64]
	ldr	r2, [sp, #32]
	bic	r3, r3, r3, asr #31
	str	r3, [sp, #64]
	vmov	r3, s15	@ int
	vcvt.s32.f32	s15, s14
	cmp	lr, r2
	vstr.32	s15, [sp, #68]	@ int
.LVL18604:
	suble	r2, lr, #1
	ldr	r1, [sp, #68]
	strle	r2, [sp, #32]
.LVL18605:
	ldr	r2, [r9, #24]
	bic	r3, r3, r3, asr #31
.LVL18606:
	cmp	r2, r1
	suble	r2, r2, #1
	strle	r2, [sp, #68]
	ldr	r1, [sp, #32]
	ldr	r2, [sp, #64]
	ldr	r0, [sp, #68]
	cmp	r3, r0
	cmple	r2, r1
	movgt	r1, #1
	movle	r1, #0
	bgt	.L18016
.LVL18607:
	vldr.32	s15, .L18110+4
.LVL18608:
	ldr	r2, [sp, #24]
	vdiv.f32	s10, s15, s28
	cmp	r2, #0
	vdiv.f32	s19, s15, s21
	vdiv.f32	s20, s15, s27
	vdiv.f32	s17, s15, s18
	beq	.L18099
	ldr	r5, [sp, #32]
	ldr	r6, [sp, #64]
	ldr	r2, [sp, #68]
	sub	r4, r5, r6
	sub	r2, r2, r3
	add	r2, r2, #1
	add	ip, r4, #1
	mul	r2, r2, ip
	cmp	r2, #64
	ble	.L18100
.L18033:
	mov	r2, #0
	str	r2, [sp, #52]
	str	r2, [sp, #56]
.LVL18609:
.L18039:
	ldr	r2, [sp, #52]
	ldr	r0, [sp, #20]
	str	r2, [sp, #8]
	ldr	r2, [sp, #56]
	mov	r1, r9
	str	r2, [sp, #12]
	ldr	r2, [sp, #68]
	add	r0, r0, #728
	str	r2, [sp, #4]
	ldr	r2, [sp, #32]
	vstr.32	s10, [sp, #36]	@ int
	str	r2, [sp]
	ldr	r2, [sp, #64]
	vstr.32	s9, [sp, #28]	@ int
	str	r3, [sp, #24]
	bl	CtrTextures_ensureTilesBut
.LVL18610:
	ldr	r3, [sp, #536]
	vldr.32	s9, [sp, #28]	@ int
	ldrb	r1, [r3]	@ zero_extendqisi2
	ldrb	r2, [r3, #4]	@ zero_extendqisi2
	vldr.32	s10, [sp, #36]	@ int
	cmp	r2, r1
	ldr	r3, [sp, #24]
	beq	.L18101
.L18040:
	mov	ip, #0
.L18042:
.LVL18611:
.LBB33543:
	add	r2, r4, #1
	str	r2, [sp, #96]
.LBB33544:
.LBB33545:
	ldr	r2, [sp, #20]
	mov	r8, r10
.LVL18612:
	add	r4, r2, #20736
	mov	r10, fp
	str	r4, [sp, #100]
	mov	fp, r9
	mov	r4, #0
	str	ip, [sp, #60]
.LVL18613:
.L18043:
.LBE33545:
.LBB33654:
.LBB33546:
.LBB33547:
	vmov	s15, r3	@ int
	vcvt.f32.s32	s15, s15
	vmul.f32	s15, s15, s28
	vadd.f32	s14, s15, s28
	vcmpe.f32	s9, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s29
	vsub.f32	s22, s16, s15
	vmovgt.f32	s15, s9
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s14, s29
	vsub.f32	s12, s15, s16
	vsub.f32	s13, s14, s16
	vcmpe.f32	s15, s14
	vmov.f32	s23, s22
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s30, s12, s17
	vmul.f32	s31, s13, s17
.LBE33547:
.LBE33546:
	ldr	r2, [sp, #100]
.LBB33558:
.LBB33548:
	vmla.f32	s23, s18, s30
.LBE33548:
.LBE33558:
	add	r2, r2, #220
	str	r2, [sp, #48]
.LBB33559:
.LBB33549:
	vmla.f32	s22, s18, s31
	movge	r2, #1
	movlt	r2, #0
	vstr.32	s29, [sp, #72]
	mov	r6, r4
	vmul.f32	s23, s23, s10
	vmul.f32	s22, s22, s10
	vstr.32	s9, [sp, #76]
	vstr.32	s18, [sp, #84]
	vstr.32	s10, [sp, #88]
	vstr.32	s17, [sp, #92]
	vmov.f32	s29, s16
.LBE33549:
.LBE33559:
.LBE33654:
	ldr	r5, [sp, #64]
.LBB33655:
.LBB33560:
.LBB33550:
	str	r2, [sp, #44]
	str	r4, [sp, #80]
	str	r3, [sp, #24]
	b	.L18054
.L18111:
	.align	2
.L18110:
	.word	981668463
	.word	1065353216
	.word	.LANCHOR12
	.word	-1030792151
.LVL18614:
.L18104:
.LBE33550:
.LBE33560:
	ldr	r3, [sp, #52]
	ldr	r1, [sp, #56]
	rsb	r2, r6, #32
	lsr	r3, r3, r6
	orr	r3, r3, r1, lsl r2
	sub	r2, r6, #32
	orr	r3, r3, r1, lsr r2
	tst	r3, #1
	beq	.L18044
	mov	r3, #1
	str	r3, [sp, #28]
.L18045:
.LVL18615:
.LBB33561:
.LBI33546:
.LBB33551:
	vmov	s15, r5	@ int
	vcvt.f32.s32	s2, s15
	vmul.f32	s16, s2, s21
.LVL18616:
	vadd.f32	s17, s16, s21
.LVL18617:
	vcmpe.f32	s24, s16
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s26
	vmovle.f32	s18, s16
	vmovgt.f32	s18, s24
.LVL18618:
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s17, s26
.LVL18619:
	vcmpe.f32	s18, s17
	vmrs	APSR_nzcv, FPSCR
	ldr	r3, [sp, #44]
	orrge	r3, r3, #1
	cmp	r3, #0
	bne	.L18046
	vsub.f32	s15, s18, s25
	vsub.f32	s17, s17, s25
.LVL18620:
.LBE33551:
.LBE33561:
	ldr	r3, [sp, #60]
.LBB33562:
.LBB33552:
	vmul.f32	s18, s15, s20
.LVL18621:
.LBE33552:
.LBE33562:
	cmp	r3, #0
.LBB33563:
.LBB33553:
	vmul.f32	s17, s17, s20
.LVL18622:
.LBE33553:
.LBE33563:
	beq	.L18047
.LVL18623:
.LBB33564:
.LBI33564:
.LBB33565:
	vldr.32	s15, [r10]
	vldr.32	s10, [r10, #4]
	vldr.32	s14, [r8]
	vsub.f32	s10, s10, s15
	vmov.f32	s8, s15
	vldr.32	s5, [r8, #4]
	vmla.f32	s8, s18, s10
.LVL18624:
.LBE33565:
.LBE33564:
.LBB33577:
.LBB33578:
	vmla.f32	s15, s17, s10
.LBE33578:
.LBE33577:
.LBB33591:
.LBB33566:
	vldr.32	s9, [r10, #12]
	vsub.f32	s5, s5, s14
.LBE33566:
.LBE33591:
.LBB33592:
.LBB33579:
	vmov.f32	s10, s14
.LBE33579:
.LBE33592:
.LBB33593:
.LBB33567:
	vldr.32	s6, [r10, #8]
.LBE33567:
.LBE33593:
.LBB33594:
.LBB33580:
	vmla.f32	s10, s17, s5
.LBE33580:
.LBE33594:
.LBB33595:
.LBB33568:
	vmla.f32	s14, s18, s5
.LVL18625:
	vldr.32	s11, [r8, #12]
	vsub.f32	s6, s6, s9
.LVL18626:
	vmov.f32	s5, s9
	vldr.32	s7, [r8, #8]
	vmla.f32	s5, s18, s6
.LVL18627:
	vsub.f32	s7, s7, s11
.LVL18628:
.LBE33568:
.LBE33595:
.LBB33596:
.LBB33581:
	vmla.f32	s9, s17, s6
.LBE33581:
.LBE33596:
.LBB33597:
.LBB33569:
	vmov.f32	s6, s11
.LBE33569:
.LBE33597:
.LBB33598:
.LBB33582:
	vmla.f32	s11, s17, s7
.LVL18629:
.LBE33582:
.LBE33598:
.LBB33599:
.LBB33570:
	vmla.f32	s6, s18, s7
.LVL18630:
.LBE33570:
.LBE33599:
.LBB33600:
.LBB33583:
	vsub.f32	s11, s11, s10
.LBE33583:
.LBE33600:
.LBB33601:
.LBB33571:
	vsub.f32	s7, s6, s14
.LBE33571:
.LBE33601:
.LBB33602:
.LBB33584:
	vmov.f32	s6, s10
.LVL18631:
.LBE33584:
.LBE33602:
.LBB33603:
.LBB33572:
	vsub.f32	s5, s5, s8
.LVL18632:
.LBE33572:
.LBE33603:
.LBB33604:
.LBB33585:
	vmla.f32	s6, s30, s11
.LBE33585:
.LBE33604:
.LBB33605:
.LBB33606:
	vmla.f32	s10, s31, s11
.LBE33606:
.LBE33605:
.LBB33612:
.LBB33613:
	vmov.f32	s11, s8
.LBE33613:
.LBE33612:
.LBB33618:
.LBB33573:
	vmla.f32	s8, s30, s5
.LVL18633:
.LBE33573:
.LBE33618:
.LBB33619:
.LBB33614:
	vmla.f32	s11, s31, s5
.LVL18634:
.LBE33614:
.LBE33619:
.LBB33620:
.LBB33574:
	vmov.f32	s5, s14
.LBE33574:
.LBE33620:
.LBB33621:
.LBB33586:
	vsub.f32	s9, s9, s15
.LBE33586:
.LBE33621:
.LBB33622:
.LBB33575:
	vmla.f32	s5, s30, s7
.LBE33575:
.LBE33622:
.LBB33623:
.LBB33615:
	vmla.f32	s14, s31, s7
.LVL18635:
.LBE33615:
.LBE33623:
.LBB33624:
.LBB33607:
	vmov.f32	s7, s15
.LBE33607:
.LBE33624:
.LBB33625:
.LBB33587:
	vmla.f32	s15, s30, s9
.LBE33587:
.LBE33625:
.LBB33626:
.LBB33608:
	vmla.f32	s7, s31, s9
.LBE33608:
.LBE33626:
.LBB33627:
.LBB33588:
	vstr.32	s6, [sp, #148]
.LBE33588:
.LBE33627:
.LBB33628:
.LBB33576:
	vstr.32	s8, [sp, #128]
	vstr.32	s5, [sp, #144]
.LVL18636:
.LBE33576:
.LBE33628:
.LBB33629:
.LBI33577:
.LBB33589:
.LBE33589:
.LBE33629:
.LBB33630:
.LBB33609:
	vstr.32	s10, [sp, #152]
.LBE33609:
.LBE33630:
.LBB33631:
.LBB33616:
	vstr.32	s11, [sp, #140]
	vstr.32	s14, [sp, #156]
.LBE33616:
.LBE33631:
.LBB33632:
.LBB33610:
	vstr.32	s7, [sp, #136]
.LBE33610:
.LBE33632:
.LBB33633:
.LBB33590:
	vstr.32	s15, [sp, #132]
.LVL18637:
.LBE33590:
.LBE33633:
.LBB33634:
.LBI33605:
.LBB33611:
.LBE33611:
.LBE33634:
.LBB33635:
.LBI33612:
.LBB33617:
.LBE33617:
.LBE33635:
	ldr	r3, [sp, #536]
	ldr	r0, [r3]	@ unaligned
	add	r3, sp, #144
	str	r3, [sp, #40]
	add	r3, sp, #128
	str	r0, [sp, #172]
	str	r3, [sp, #36]
	str	r0, [sp, #168]
	str	r0, [sp, #164]
	str	r0, [sp, #160]
.L18048:
	ldr	r3, [sp, #20]
	ldr	r2, [sp, #48]
	add	r9, r3, #28672
	ldr	r3, [r9, #988]
	cmp	r3, r2
	beq	.L18102
.L18049:
	ldr	r3, .L18110+8
	ldrb	r3, [r3, #125]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18050
.LVL18638:
.LBB33636:
.LBI33636:
.LBB33637:
	ldr	r0, [sp, #20]
	add	r3, r0, #12288
	ldrb	r3, [r3, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18050
	ldr	r2, [sp, #40]
	ldr	r1, [sp, #36]
	bl	quadOutsideView.part.0
.LVL18639:
.LBE33637:
.LBE33636:
	cmp	r0, #0
	bne	.L18046
.L18050:
	vsub.f32	s2, s25, s16
.LBB33638:
.LBB33554:
	vmov.f32	s15, s2
	vmla.f32	s2, s27, s17
	vmla.f32	s15, s27, s18
.LBE33554:
.LBE33638:
	ldr	r3, [sp, #28]
.LBB33639:
.LBB33555:
	vmul.f32	s15, s15, s19
.LBE33555:
.LBE33639:
	cmp	r3, #0
.LBB33640:
.LBB33556:
	vmul.f32	s2, s2, s19
.LBE33556:
.LBE33640:
	beq	.L18051
	add	r3, sp, #176
	ldr	r2, [r3, r6, lsl #2]
	add	r3, sp, #112
	str	r3, [sp]
	add	r3, sp, #124
	str	r3, [sp, #12]
	add	r3, sp, #120
	str	r3, [sp, #8]
	add	r3, sp, #116
	vmov.f32	s1, s28
	str	r3, [sp, #4]
	add	r1, sp, #104
	vmov.f32	s0, s21
	mov	r3, #0
	ldr	r0, [sp, #20]
	vstr.32	s15, [sp, #112]
	vstr.32	s2, [sp, #120]
	vstr.32	s23, [sp, #116]
	vstr.32	s22, [sp, #124]
	bl	palDrawFrom
.LVL18640:
	vldr.32	s15, [sp, #112]
.LVL18641:
	mov	r1, r0
	vldr.32	s1, [sp, #116]
.LVL18642:
	vldr.32	s2, [sp, #120]
.LVL18643:
	vldr.32	s3, [sp, #124]
.LVL18644:
.L18052:
	ldrd	r2, [sp, #36]
	add	r0, sp, #160
	str	r0, [sp]
	vmov.f32	s0, s15
	ldr	r0, [sp, #20]
	bl	emitQuad
.LVL18645:
	mov	r3, #0
	str	r3, [r9, #544]
.LVL18646:
.L18046:
.LBE33655:
	ldr	r3, [sp, #32]
	add	r5, r5, #1
.LVL18647:
	cmp	r3, r5
	add	r6, r6, #1
.LVL18648:
	blt	.L18103
.LVL18649:
.L18054:
.LBB33656:
	ldr	r4, [fp, #20]
	ldr	r3, [sp, #24]
	ldr	r7, [fp, #28]
	mla	r4, r4, r3, r5
	cmp	r6, #63
	rsb	r4, r4, r4, lsl #4
	add	r4, r7, r4, lsl #2
.LVL18650:
	bls	.L18104
.L18044:
.LVL18651:
	ldrb	r3, [r4, #41]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18046
	mov	r3, #0
	str	r3, [sp, #28]
	b	.L18045
.LVL18652:
.L18103:
.LBE33656:
.LBE33544:
	ldr	r3, [sp, #24]
	ldr	r2, [sp, #68]
	add	r3, r3, #1
	ldr	r4, [sp, #80]
.LVL18653:
	cmp	r2, r3
	ldr	r2, [sp, #96]
	vmov.f32	s16, s29
	vldr.32	s9, [sp, #76]
	vldr.32	s18, [sp, #84]
	vldr.32	s10, [sp, #88]
	vldr.32	s17, [sp, #92]
	vldr.32	s29, [sp, #72]
.LVL18654:
	add	r4, r4, r2
.LVL18655:
	bge	.L18043
.LVL18656:
.L18016:
.LBE33543:
	add	sp, sp, #436
	@ sp needed
	vldm	sp!, {d8-d15}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL18657:
.L18018:
.LBB33659:
.LBI33534:
.LBB33537:
	ldr	r1, [sp, #20]
.LVL18658:
	add	r2, r1, #24576
	ldrb	r2, [r2, #1464]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18056
	add	r2, r1, #28672
	ldrb	r2, [r2, #480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18056
	add	r0, r1, #728
.LVL18659:
	bl	CtrTextures_roomThrashing
.LVL18660:
	subs	r4, r0, #0
	bne	.L18105
	ldr	r5, [sp, #20]
	add	r1, sp, #104
.LVL18661:
	mov	r0, r5
	bl	palPlanFor
.LVL18662:
	subs	r3, r0, #0
	str	r3, [sp, #24]
.LBE33537:
.LBE33659:
	ldr	r3, [r5, #736]
.LBB33660:
.LBB33538:
	beq	.L18020
	ldrb	r2, [sp, #108]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18023
	ldrb	r2, [sp, #110]	@ zero_extendqisi2
	cmp	r2, #0
	strne	r4, [sp, #24]
	bne	.L18020
.L18023:
	ldrb	r2, [sp, #109]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18020
	ldrb	r2, [sp, #111]	@ zero_extendqisi2
	cmp	r2, #0
	ldr	r2, [sp, #24]
	movne	r2, #0
	str	r2, [sp, #24]
.LVL18663:
.L18020:
.LBE33538:
.LBE33660:
	sub	r8, r9, r3
	ldr	r3, .L18110+12
	asr	r8, r8, #2
	mul	r8, r3, r8
.L18109:
.LVL18664:
	ldr	lr, [r9, #20]
	cmp	lr, #1
	bne	.L18025
.L18098:
	ldr	r3, [r9, #24]
	cmp	r3, #1
	bne	.L18025
.LBB33661:
	vdiv.f32	s18, s16, s28
	vdiv.f32	s17, s25, s21
	vdiv.f32	s16, s24, s21
.LVL18665:
	vdiv.f32	s19, s29, s28
	ldr	r1, [sp, #24]
.LBE33661:
.LBB33674:
.LBB33539:
	ldr	r0, [sp, #20]
.LBE33539:
.LBE33674:
.LBB33675:
	cmp	r1, #0
	vstr.32	s17, [sp, #128]
	vstr.32	s18, [sp, #144]
	vstr.32	s16, [sp, #160]
	vstr.32	s19, [sp, #176]
.LBE33675:
.LBB33676:
.LBB33540:
	add	r4, r0, #728
.LBE33540:
.LBE33676:
.LBB33677:
	beq	.L18026
	mov	r5, #0
	vmov.f32	s5, s19
	vmov.f32	s4, s16
	vmov.f32	s3, s18
	vmov.f32	s2, s17
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	mov	r3, r8
	add	r2, sp, #104
	str	r5, [sp]
	bl	palReadyCopy
.LVL18666:
	subs	r6, r0, #0
	bne	.L18106
.LVL18667:
.L18026:
	mov	r0, r4
	mov	r4, #0
	mov	r1, r9
	mov	r3, r4
	mov	r2, r4
	str	r4, [sp, #4]
	str	r4, [sp]
	bl	CtrTextures_ensureTiles
.LVL18668:
	ldr	r5, [r9, #28]
	ldrb	r3, [r5, #41]	@ zero_extendqisi2
	cmp	r3, r4
	beq	.L18016
.LVL18669:
.LBB33662:
.LBI33662:
.LBB33663:
	ldr	r3, [sp, #20]
	add	r3, r3, #24576
	ldrb	r3, [r3, #1464]	@ zero_extendqisi2
	cmp	r3, r4
	bne	.L18107
.LVL18670:
.L18029:
.LBB33664:
.LBI33664:
.LBB33665:
.LBB33666:
.LBI33666:
.LBB33667:
	ldr	r1, [r5, #52]
	cmp	r1, #0
	moveq	r1, r5
.LVL18671:
.L18027:
.LBE33667:
.LBE33666:
.LBE33665:
.LBE33664:
.LBE33663:
.LBE33662:
	ldr	r0, [sp, #536]
	ldr	r4, [sp, #20]
	mov	r3, r10
	mov	r2, fp
	str	r0, [sp]
	vmov.f32	s3, s19
	vmov.f32	s2, s16
	vmov.f32	s1, s18
	vmov.f32	s0, s17
	mov	r0, r4
	bl	emitQuad
.LVL18672:
	mov	r2, #0
	add	r3, r4, #28672
	str	r2, [r3, #544]
	b	.L18016
.LVL18673:
.L18047:
.LBE33677:
.LBB33678:
.LBB33658:
.LBB33657:
	add	r3, sp, #160
	add	r2, sp, #128
	str	r3, [sp, #4]
	add	r3, sp, #144
	vmov.f32	s1, s30
	vmov.f32	s0, s18
	mov	r1, r8
	mov	r0, r10
	str	r2, [sp, #36]
	str	r3, [sp, #40]
	str	r3, [sp]
	mov	r3, r2
	ldr	r2, [sp, #536]
	bl	quadPoint
.LVL18674:
	add	r3, sp, #164
	str	r3, [sp, #4]
	add	r3, sp, #148
	vmov.f32	s0, s17
	mov	r1, r8
	mov	r0, r10
	ldr	r2, [sp, #536]
	str	r3, [sp]
	add	r3, sp, #132
	bl	quadPoint
.LVL18675:
	add	r3, sp, #168
	str	r3, [sp, #4]
	add	r3, sp, #152
	vmov.f32	s0, s17
	mov	r1, r8
	mov	r0, r10
	ldr	r2, [sp, #536]
	str	r3, [sp]
	vmov.f32	s1, s31
	add	r3, sp, #136
	bl	quadPoint
.LVL18676:
	add	r3, sp, #172
	str	r3, [sp, #4]
	add	r3, sp, #156
	str	r3, [sp]
	vmov.f32	s0, s18
	mov	r1, r8
	mov	r0, r10
	ldr	r2, [sp, #536]
	add	r3, sp, #140
	bl	quadPoint
.LVL18677:
	b	.L18048
.L18051:
.LBB33641:
.LBB33642:
	ldr	r3, [sp, #20]
.LBE33642:
.LBE33641:
	ldr	r2, [fp, #20]
.LBB33650:
.LBB33647:
	add	r3, r3, #24576
	ldrb	r3, [r3, #1464]	@ zero_extendqisi2
	cmp	r3, #0
.LBE33647:
.LBE33650:
	ldr	r3, [sp, #24]
.LBB33651:
.LBB33557:
	vmoveq.f32	s3, s22
	vmoveq.f32	s1, s23
.LBE33557:
.LBE33651:
	mla	r2, r2, r3, r5
.LVL18678:
.LBB33652:
.LBI33641:
.LBB33648:
	bne	.L18108
.LVL18679:
.L18053:
.LBB33643:
.LBI33643:
.LBB33644:
	rsb	r2, r2, r2, lsl #4
.LVL18680:
	add	r7, r7, r2, lsl #2
.LVL18681:
.LBB33645:
.LBI33645:
.LBB33646:
	ldr	r1, [r7, #52]
	cmp	r1, #0
	moveq	r1, r7
	b	.L18052
.LVL18682:
.L18102:
.LBE33646:
.LBE33645:
.LBE33644:
.LBE33643:
.LBE33648:
.LBE33652:
	ldr	r3, .L18110+8
	ldrb	r3, [r3]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18050
	b	.L18049
.LVL18683:
.L18108:
.LBB33653:
.LBB33649:
	add	r3, sp, #112
.LVL18684:
	str	r3, [sp]
	add	r3, sp, #124
.LVL18685:
	str	r3, [sp, #12]
	add	r3, sp, #120
.LVL18686:
	str	r3, [sp, #8]
	add	r3, sp, #116
.LVL18687:
	mov	r1, fp
	str	r3, [sp, #4]
	ldr	r0, [sp, #20]
	mov	r3, r4
.LVL18688:
	vstr.32	s15, [sp, #112]
	vstr.32	s2, [sp, #120]
	str	r2, [sp, #28]
	vstr.32	s23, [sp, #116]
	vstr.32	s22, [sp, #124]
	bl	palTileTexSlow
.LVL18689:
	cmp	r4, r0
	vldr.32	s15, [sp, #112]
.LVL18690:
	mov	r1, r0
	vldr.32	s1, [sp, #116]
.LVL18691:
	vldr.32	s2, [sp, #120]
.LVL18692:
	vldr.32	s3, [sp, #124]
.LVL18693:
	ldr	r2, [sp, #28]
	ldreq	r7, [fp, #28]
	bne	.L18052
	b	.L18053
.LVL18694:
.L18100:
.LBE33649:
.LBE33653:
.LBE33657:
.LBE33658:
.LBE33678:
.LBB33679:
	mov	r2, r1
	str	lr, [sp, #48]
	mla	r1, lr, r3, r6
	str	fp, [sp, #80]
	vmul.f32	s13, s18, s17
	vmul.f32	s23, s27, s20
.LBE33679:
	mov	r6, r2
.LVL18695:
	mov	r7, r2
	vmov.f32	s30, s18
	mov	lr, r3
	vstr.32	s17, [sp, #60]
	mov	fp, r5
.LVL18696:
	str	r3, [sp, #56]
	str	r4, [sp, #72]
	str	ip, [sp, #52]
	str	r9, [sp, #76]
	str	r10, [sp, #84]
.LVL18697:
.L18034:
.LBB33694:
.LBB33680:
.LBB33681:
.LBB33682:
.LBB33683:
.LBB33684:
	vmov	s15, lr	@ int
	vcvt.f32.s32	s15, s15
	vmul.f32	s15, s15, s28
	vadd.f32	s14, s15, s28
	vcmpe.f32	s9, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s29
	vsub.f32	s12, s16, s15
	vmovgt.f32	s15, s9
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s14, s29
	vsub.f32	s11, s15, s16
	vcmpe.f32	s15, s14
	vmov.f32	s22, s12
	vsub.f32	s14, s14, s16
	vmrs	APSR_nzcv, FPSCR
	vmla.f32	s22, s11, s13
	vmla.f32	s12, s14, s13
	movge	r9, #1
	vmov.f32	s17, s23
	mov	r4, r2
	vmov.f32	s23, s16
	vmul.f32	s22, s22, s10
	vmov.f32	s16, s19
.LVL18698:
	vmul.f32	s18, s12, s10
	movlt	r9, #0
	vmov.f32	s31, s9
	vstr.32	s10, [sp, #44]
	vmov.f32	s19, s13
.LBE33684:
.LBE33683:
.LBE33682:
	ldr	r5, [sp, #64]
.LBB33693:
	sub	r10, r1, r2
	str	r2, [sp, #28]
	str	r1, [sp, #36]
	str	lr, [sp, #40]
.LVL18699:
.L18038:
.LBB33689:
.LBI33683:
.LBB33685:
	vmov	s15, r5	@ int
	vcvt.f32.s32	s2, s15
	vmul.f32	s2, s2, s21
.LVL18700:
	vadd.f32	s15, s2, s21
.LVL18701:
	vcmpe.f32	s24, s2
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s26
	vmovle.f32	s14, s2
	vmovgt.f32	s14, s24
.LVL18702:
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s15, s26
.LVL18703:
	vcmpe.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, r9
	orrge	r3, r9, #1
	cmp	r3, #0
.LBE33685:
.LBE33689:
	add	r2, r10, r4
.LBB33690:
.LBB33686:
	bne	.L18036
.LBE33686:
.LBE33690:
	ldrd	r0, [sp, #20]
	vsub.f32	s2, s25, s2
.LVL18704:
.LBB33691:
.LBB33687:
.LBE33687:
.LBE33691:
.LBB33692:
.LBB33688:
	vsub.f32	s15, s15, s25
.LVL18705:
	vsub.f32	s14, s14, s25
.LVL18706:
	vmov.f32	s4, s2
	vmla.f32	s2, s14, s17
.LVL18707:
	vmla.f32	s4, s15, s17
.LVL18708:
.LBE33688:
.LBE33692:
	mov	r3, r8
	str	r2, [sp]
	vmov.f32	s5, s18
	add	r2, sp, #104
	vmov.f32	s3, s22
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	vmul.f32	s4, s4, s16
	vmul.f32	s2, s2, s16
	bl	palReadyCopy
.LVL18709:
	mov	r2, #1
	cmp	r0, #0
	add	r3, sp, #176
	str	r0, [r3, r4, lsl #2]
	sub	r3, r4, #32
	lsl	r3, r2, r3
	rsb	r1, r4, #32
	orr	r3, r3, r2, lsr r1
	orr	r2, r6, r2, lsl r4
	movne	r6, r2
.LVL18710:
	orrne	r7, r3, r7
.LVL18711:
.L18036:
.LBE33693:
	add	r5, r5, #1
.LVL18712:
	cmp	fp, r5
	add	r4, r4, #1
.LVL18713:
	bge	.L18038
.LBE33681:
	ldr	lr, [sp, #40]
	ldr	r3, [sp, #68]
	add	lr, lr, #1
	ldr	r2, [sp, #28]
	cmp	r3, lr
	ldr	r3, [sp, #52]
	ldr	r1, [sp, #36]
	add	r2, r2, r3
.LVL18714:
	ldr	r3, [sp, #48]
	vmov.f32	s13, s19
	vmov.f32	s9, s31
	vmov.f32	s19, s16
	vldr.32	s10, [sp, #44]
	vmov.f32	s16, s23
	add	r1, r1, r3
	vmov.f32	s23, s17
.LVL18715:
	bge	.L18034
.LVL18716:
	add	r4, sp, #72
	ldr	r3, [sp, #56]
	vmov.f32	s18, s30
	ldm	r4, {r4, r9, fp}
.LVL18717:
	vldr.32	s17, [sp, #60]
	strd	r6, [sp, #52]
.LVL18718:
	ldr	r10, [sp, #84]
	b	.L18039
.LVL18719:
.L18056:
.LBE33680:
.LBE33694:
.LBB33695:
.LBB33541:
	str	r2, [sp, #24]
	b	.L18020
.LVL18720:
.L18105:
	mov	r3, #0
	str	r3, [sp, #24]
.LBE33541:
.LBE33695:
	ldr	r3, [sp, #20]
	ldr	r3, [r3, #736]
.LVL18721:
	sub	r8, r9, r3
	ldr	r3, .L18110+12
	asr	r8, r8, #2
	mul	r8, r3, r8
	b	.L18109
.LVL18722:
.L18101:
	ldr	r1, [sp, #536]
	ldrb	r0, [r1, #1]	@ zero_extendqisi2
	ldrb	r1, [r1, #5]	@ zero_extendqisi2
	cmp	r1, r0
	bne	.L18040
	ldr	r0, [sp, #536]
	ldr	ip, [sp, #536]
	ldrb	r0, [r0, #2]	@ zero_extendqisi2
	ldrb	ip, [ip, #6]	@ zero_extendqisi2
	cmp	ip, r0
	bne	.L18040
	ldr	ip, [sp, #536]
	ldrb	lr, [ip, #3]	@ zero_extendqisi2
	ldrb	ip, [ip, #7]	@ zero_extendqisi2
	cmp	ip, lr
	bne	.L18040
	ldr	ip, [sp, #536]
	ldrb	ip, [ip, #8]	@ zero_extendqisi2
	cmp	ip, r2
	bne	.L18040
	ldr	r2, [sp, #536]
	ldrb	r5, [r2, #9]	@ zero_extendqisi2
	cmp	r5, r1
	bne	.L18040
	ldrb	r2, [r2, #10]	@ zero_extendqisi2
	cmp	r2, r0
	bne	.L18040
	ldr	r2, [sp, #536]
	ldrb	r2, [r2, #11]	@ zero_extendqisi2
	cmp	r2, lr
	bne	.L18040
	ldr	r2, [sp, #536]
	ldrb	r2, [r2, #12]	@ zero_extendqisi2
	cmp	r2, ip
	bne	.L18040
	ldr	r2, [sp, #536]
	ldrb	r2, [r2, #13]	@ zero_extendqisi2
	cmp	r2, r5
	bne	.L18040
	ldr	r2, [sp, #536]
	ldrb	r2, [r2, #14]	@ zero_extendqisi2
	cmp	r2, r0
	bne	.L18040
	ldr	r2, [sp, #536]
	ldrb	ip, [r2, #15]	@ zero_extendqisi2
	sub	ip, ip, lr
	clz	ip, ip
	lsr	ip, ip, #5
	b	.L18042
.LVL18723:
.L18099:
	ldr	r2, [sp, #32]
	ldr	r1, [sp, #64]
	sub	r4, r2, r1
	b	.L18033
.LVL18724:
.L18106:
.LBB33696:
	mov	r1, r9
	mov	r8, #1
.LVL18725:
	mov	r9, #0
.LVL18726:
	mov	r0, r4
.LVL18727:
	mov	r3, r5
	mov	r2, r5
	strd	r8, [sp, #8]
	str	r5, [sp, #4]
	str	r5, [sp]
	bl	CtrTextures_ensureTilesBut
.LVL18728:
	add	r0, sp, #176
	str	r0, [sp, #12]
	add	r0, sp, #160
	str	r0, [sp, #8]
	add	r0, sp, #144
	str	r0, [sp, #4]
	add	r0, sp, #128
	add	r1, sp, #104
	str	r0, [sp]
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	mov	r3, r5
	mov	r2, r6
	ldr	r0, [sp, #20]
	bl	palDrawFrom
.LVL18729:
	vldr.32	s17, [sp, #128]
	mov	r1, r0
.LVL18730:
	vldr.32	s18, [sp, #144]
	vldr.32	s16, [sp, #160]
	vldr.32	s19, [sp, #176]
	b	.L18027
.LVL18731:
.L18107:
.LBB33671:
.LBB33668:
	add	r3, sp, #176
.LVL18732:
	str	r3, [sp, #12]
	add	r3, sp, #160
.LVL18733:
	str	r3, [sp, #8]
	add	r3, sp, #144
.LVL18734:
	str	r3, [sp, #4]
	add	r3, sp, #128
.LVL18735:
	mov	r1, r9
	str	r3, [sp]
	mov	r2, r4
	mov	r3, r5
.LVL18736:
	ldr	r0, [sp, #20]
	bl	palTileTexSlow
.LVL18737:
	cmp	r5, r0
.LBE33668:
.LBE33671:
	vldr.32	s17, [sp, #128]
.LBB33672:
.LBB33669:
	mov	r1, r0
.LVL18738:
.LBE33669:
.LBE33672:
	vldr.32	s18, [sp, #144]
	vldr.32	s16, [sp, #160]
	vldr.32	s19, [sp, #176]
.LBB33673:
.LBB33670:
	bne	.L18027
	ldr	r5, [r9, #28]
.LVL18739:
	b	.L18029
.LBE33670:
.LBE33673:
.LBE33696:
.LFE558:
	.size	emitPageTiles, .-emitPageTiles
@@ o3ds helper
emitPageTiles:
.LVL18516:
.LFB558:
	@ args = 4, pretend = 0, frame = 408
	@ frame_needed = 0, uses_anonymous_args = 0
	vldr.32	s15, [r1, #12]	@ int
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11, d12, d13, d14, d15}
	vcvt.f32.s32	s21, s15
	vldr.32	s15, [r1, #16]	@ int
	mov	r10, r3
	ldr	r3, [r0, #736]
.LVL18517:
	mov	fp, r0
	cmp	r3, r1
	mov	r9, r1
	vmov.f32	s25, s0
	vmov.f32	s16, s1
	vmov.f32	s24, s2
	vmov.f32	s29, s3
	mov	r8, r2
	vcvt.f32.s32	s28, s15
	sub	sp, sp, #428
	bhi	.L18227
	ldr	r2, [r0, #740]
.LVL18518:
	add	r2, r2, r2, lsl #2
	add	r2, r2, r2, lsl #2
	add	r2, r3, r2, lsl #2
	cmp	r1, r2
	bcc	.L18228
.L18227:
	mov	r2, #0
	mvn	r3, #0
	ldr	lr, [r9, #20]
	strd	r2, [sp, #20]
.LVL18519:
	cmp	lr, #1
	beq	.L18307
.LVL18520:
.L18235:
	vsub.f32	s27, s24, s25
.LVL18521:
	vsub.f32	s18, s29, s16
.LVL18522:
	vcmp.f32	s27, #0
	vmrs	APSR_nzcv, FPSCR
	vcmp.f32	s18, #0
	moveq	r3, #1
	movne	r3, #0
	vmrs	APSR_nzcv, FPSCR
	orreq	r3, r3, #1
	cmp	r3, #0
	bne	.L18226
	vcmpe.f32	s24, s25
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s29, s16
	vmovle.f32	s26, s25
	vmovgt.f32	s26, s24
	vldr.32	s15, .L18318
	vmovgt.f32	s24, s25
.LVL18523:
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s13, s26, s15
	vmovle.f32	s9, s29
	vmovgt.f32	s9, s16
.LVL18524:
	vdiv.f32	s14, s24, s21
	vmovle.f32	s29, s16
.LVL18525:
	vdiv.f32	s12, s13, s21
	vsub.f32	s15, s29, s15
	vcvt.s32.f32	s14, s14
	vdiv.f32	s13, s9, s28
	vstr.32	s14, [sp, #60]	@ int
	vdiv.f32	s14, s15, s28
	vcvt.s32.f32	s15, s12
	vstr.32	s15, [sp, #28]	@ int
.LVL18526:
	vcvt.s32.f32	s15, s13
.LVL18527:
	ldr	r3, [sp, #60]
	ldr	r2, [sp, #28]
	bic	r3, r3, r3, asr #31
	str	r3, [sp, #60]
	vmov	r3, s15	@ int
	vcvt.s32.f32	s15, s14
	cmp	lr, r2
	vstr.32	s15, [sp, #64]	@ int
.LVL18528:
	suble	r2, lr, #1
	ldr	r1, [sp, #64]
	strle	r2, [sp, #28]
.LVL18529:
	ldr	r2, [r9, #24]
	bic	r3, r3, r3, asr #31
.LVL18530:
	cmp	r2, r1
	suble	r2, r2, #1
	strle	r2, [sp, #64]
	ldr	r1, [sp, #28]
	ldr	r2, [sp, #60]
	ldr	r0, [sp, #64]
	cmp	r3, r0
	cmple	r2, r1
	movgt	r1, #1
	movle	r1, #0
	bgt	.L18226
.LVL18531:
	vldr.32	s15, .L18318+4
.LVL18532:
	ldr	r2, [sp, #20]
	vdiv.f32	s10, s15, s28
	cmp	r2, #0
	vdiv.f32	s19, s15, s21
	vdiv.f32	s20, s15, s27
	vdiv.f32	s17, s15, s18
	beq	.L18308
	ldr	r5, [sp, #28]
	ldr	r6, [sp, #60]
	ldr	r2, [sp, #64]
	sub	r4, r5, r6
	sub	r2, r2, r3
	add	r2, r2, #1
	add	ip, r4, #1
	mul	r2, r2, ip
	cmp	r2, #64
	ble	.L18309
.L18243:
	mov	r2, #0
	str	r2, [sp, #48]
	str	r2, [sp, #52]
.LVL18533:
.L18249:
	ldr	r2, [sp, #48]
	mov	r1, r9
	str	r2, [sp, #8]
	ldr	r2, [sp, #52]
	add	r0, fp, #728
	str	r2, [sp, #12]
	ldr	r2, [sp, #64]
	vstr.32	s10, [sp, #32]	@ int
	str	r2, [sp, #4]
	ldr	r2, [sp, #28]
	vstr.32	s9, [sp, #24]	@ int
.LVL18534:
	str	r2, [sp]
	ldr	r2, [sp, #60]
	str	r3, [sp, #20]
	bl	CtrTextures_ensureTilesBut
.LVL18535:
	ldr	r3, [sp, #528]
	vldr.32	s9, [sp, #24]	@ int
	ldrb	r1, [r3]	@ zero_extendqisi2
	ldrb	r2, [r3, #4]	@ zero_extendqisi2
	vldr.32	s10, [sp, #32]	@ int
	cmp	r2, r1
	ldr	r3, [sp, #20]
	beq	.L18310
.L18250:
	mov	ip, #0
.L18252:
.LVL18536:
.LBB33202:
	mov	r2, r10
	add	r4, r4, #1
	mov	r10, r8
	str	r4, [sp, #92]
	mov	r8, fp
	mov	r4, #0
	mov	fp, r2
.LVL18537:
	str	ip, [sp, #56]
.LVL18538:
.L18253:
.LBB33203:
.LBB33204:
.LBB33205:
.LBB33206:
	vmov	s15, r3	@ int
	vcvt.f32.s32	s15, s15
	vmul.f32	s15, s15, s28
	vadd.f32	s14, s15, s28
	vcmpe.f32	s9, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s29
	vsub.f32	s22, s16, s15
	vmovgt.f32	s15, s9
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s14, s29
	vsub.f32	s12, s15, s16
	vsub.f32	s13, s14, s16
	vcmpe.f32	s15, s14
	vmov.f32	s23, s22
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s30, s12, s17
	vmul.f32	s31, s13, s17
.LBE33206:
.LBE33205:
	add	r2, r8, #28672
	str	r2, [sp, #40]
.LBB33216:
.LBB33207:
	vmla.f32	s23, s18, s30
	movge	r2, #1
	vmla.f32	s22, s18, s31
	movlt	r2, #0
	vstr.32	s29, [sp, #68]
	mov	r6, r4
	vmul.f32	s23, s23, s10
	vmul.f32	s22, s22, s10
	vstr.32	s9, [sp, #72]
	vstr.32	s18, [sp, #80]
	vstr.32	s10, [sp, #84]
	vstr.32	s17, [sp, #88]
	vmov.f32	s29, s16
.LBE33207:
.LBE33216:
.LBE33204:
	ldr	r5, [sp, #60]
.LBB33311:
.LBB33217:
.LBB33208:
	str	r2, [sp, #44]
	str	r4, [sp, #76]
	str	r3, [sp, #20]
	b	.L18264
.L18319:
	.align	2
.L18318:
	.word	981668463
	.word	1065353216
	.word	ctrTileInside
	.word	-1030792151
	.word	ctrTcSetIn
.LVL18539:
.L18313:
.LBE33208:
.LBE33217:
	ldr	r3, [sp, #48]
	ldr	r1, [sp, #52]
	rsb	r2, r6, #32
	lsr	r3, r3, r6
	orr	r3, r3, r1, lsl r2
	sub	r2, r6, #32
	orr	r3, r3, r1, lsr r2
	tst	r3, #1
	beq	.L18254
	mov	r3, #1
	str	r3, [sp, #24]
.L18255:
.LVL18540:
.LBB33218:
.LBI33205:
.LBB33209:
	vmov	s15, r5	@ int
	vcvt.f32.s32	s2, s15
	vmul.f32	s16, s2, s21
.LVL18541:
	vadd.f32	s17, s16, s21
.LVL18542:
	vcmpe.f32	s24, s16
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s26
	vmovle.f32	s18, s16
	vmovgt.f32	s18, s24
.LVL18543:
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s17, s26
.LVL18544:
	vcmpe.f32	s18, s17
	vmrs	APSR_nzcv, FPSCR
	ldr	r3, [sp, #44]
	orrge	r3, r3, #1
	cmp	r3, #0
	bne	.L18256
	vsub.f32	s15, s18, s25
	vsub.f32	s17, s17, s25
.LVL18545:
.LBE33209:
.LBE33218:
	ldr	r3, [sp, #56]
.LBB33219:
.LBB33210:
	vmul.f32	s18, s15, s20
.LVL18546:
.LBE33210:
.LBE33219:
	cmp	r3, #0
.LBB33220:
.LBB33211:
	vmul.f32	s17, s17, s20
.LVL18547:
.LBE33211:
.LBE33220:
	beq	.L18257
.LVL18548:
.LBB33221:
.LBI33221:
.LBB33222:
	vldr.32	s15, [r10]
	vldr.32	s10, [r10, #4]
	vldr.32	s14, [fp]
	vsub.f32	s10, s10, s15
	vmov.f32	s8, s15
	vldr.32	s5, [fp, #4]
	vmla.f32	s8, s18, s10
.LVL18549:
.LBE33222:
.LBE33221:
.LBB33234:
.LBB33235:
	vmla.f32	s15, s17, s10
.LBE33235:
.LBE33234:
.LBB33248:
.LBB33223:
	vldr.32	s9, [r10, #12]
	vsub.f32	s5, s5, s14
.LBE33223:
.LBE33248:
.LBB33249:
.LBB33236:
	vmov.f32	s10, s14
.LBE33236:
.LBE33249:
.LBB33250:
.LBB33224:
	vldr.32	s6, [r10, #8]
.LBE33224:
.LBE33250:
.LBB33251:
.LBB33237:
	vmla.f32	s10, s17, s5
.LBE33237:
.LBE33251:
.LBB33252:
.LBB33225:
	vmla.f32	s14, s18, s5
.LVL18550:
	vldr.32	s11, [fp, #12]
	vsub.f32	s6, s6, s9
.LVL18551:
	vmov.f32	s5, s9
	vldr.32	s7, [fp, #8]
	vmla.f32	s5, s18, s6
.LVL18552:
	vsub.f32	s7, s7, s11
.LVL18553:
.LBE33225:
.LBE33252:
.LBB33253:
.LBB33238:
	vmla.f32	s9, s17, s6
.LBE33238:
.LBE33253:
.LBB33254:
.LBB33226:
	vmov.f32	s6, s11
.LBE33226:
.LBE33254:
.LBB33255:
.LBB33239:
	vmla.f32	s11, s17, s7
.LVL18554:
.LBE33239:
.LBE33255:
.LBB33256:
.LBB33227:
	vmla.f32	s6, s18, s7
.LVL18555:
.LBE33227:
.LBE33256:
.LBB33257:
.LBB33240:
	vsub.f32	s11, s11, s10
.LBE33240:
.LBE33257:
.LBB33258:
.LBB33228:
	vsub.f32	s7, s6, s14
.LBE33228:
.LBE33258:
.LBB33259:
.LBB33241:
	vmov.f32	s6, s10
.LVL18556:
.LBE33241:
.LBE33259:
.LBB33260:
.LBB33229:
	vsub.f32	s5, s5, s8
.LVL18557:
.LBE33229:
.LBE33260:
.LBB33261:
.LBB33242:
	vmla.f32	s6, s30, s11
.LBE33242:
.LBE33261:
.LBB33262:
.LBB33263:
	vmla.f32	s10, s31, s11
.LBE33263:
.LBE33262:
.LBB33269:
.LBB33270:
	vmov.f32	s11, s8
.LBE33270:
.LBE33269:
.LBB33275:
.LBB33230:
	vmla.f32	s8, s30, s5
.LVL18558:
.LBE33230:
.LBE33275:
.LBB33276:
.LBB33271:
	vmla.f32	s11, s31, s5
.LVL18559:
.LBE33271:
.LBE33276:
.LBB33277:
.LBB33231:
	vmov.f32	s5, s14
.LBE33231:
.LBE33277:
.LBB33278:
.LBB33243:
	vsub.f32	s9, s9, s15
.LBE33243:
.LBE33278:
.LBB33279:
.LBB33232:
	vmla.f32	s5, s30, s7
.LBE33232:
.LBE33279:
.LBB33280:
.LBB33272:
	vmla.f32	s14, s31, s7
.LVL18560:
.LBE33272:
.LBE33280:
.LBB33281:
.LBB33264:
	vmov.f32	s7, s15
.LBE33264:
.LBE33281:
.LBB33282:
.LBB33244:
	vmla.f32	s15, s30, s9
.LBE33244:
.LBE33282:
.LBB33283:
.LBB33265:
	vmla.f32	s7, s31, s9
.LBE33265:
.LBE33283:
.LBB33284:
.LBB33245:
	vstr.32	s6, [sp, #140]
.LBE33245:
.LBE33284:
.LBB33285:
.LBB33233:
	vstr.32	s8, [sp, #120]
	vstr.32	s5, [sp, #136]
.LVL18561:
.LBE33233:
.LBE33285:
.LBB33286:
.LBI33234:
.LBB33246:
.LBE33246:
.LBE33286:
.LBB33287:
.LBB33266:
	vstr.32	s10, [sp, #144]
.LBE33266:
.LBE33287:
.LBB33288:
.LBB33273:
	vstr.32	s11, [sp, #132]
	vstr.32	s14, [sp, #148]
.LBE33273:
.LBE33288:
.LBB33289:
.LBB33267:
	vstr.32	s7, [sp, #128]
.LBE33267:
.LBE33289:
.LBB33290:
.LBB33247:
	vstr.32	s15, [sp, #124]
.LVL18562:
.LBE33247:
.LBE33290:
.LBB33291:
.LBI33262:
.LBB33268:
.LBE33268:
.LBE33291:
.LBB33292:
.LBI33269:
.LBB33274:
.LBE33274:
.LBE33292:
	ldr	r3, [sp, #528]
	ldr	r0, [r3]	@ unaligned
	add	r3, sp, #136
	str	r3, [sp, #36]
	add	r3, sp, #120
	str	r0, [sp, #164]
	str	r3, [sp, #32]
	str	r0, [sp, #160]
	str	r0, [sp, #156]
	str	r0, [sp, #152]
.L18258:
	ldr	r3, [sp, #40]
	ldr	r2, [r3, #988]
	add	r3, r8, #20736
	add	r3, r3, #220
	cmp	r2, r3
	beq	.L18311
.L18259:
	ldr	r3, .L18318+8
	ldrb	r3, [r3]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18260
.LVL18563:
.LBB33293:
.LBI33293:
.LBB33294:
	add	r3, r8, #12288
	ldrb	r3, [r3, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18260
	mov	r0, r8
	ldr	r2, [sp, #36]
	ldr	r1, [sp, #32]
	bl	quadOutsideView.part.0
.LVL18564:
.LBE33294:
.LBE33293:
	cmp	r0, #0
	bne	.L18256
.L18260:
	vsub.f32	s2, s25, s16
.LBB33295:
.LBB33212:
	vmov.f32	s15, s2
	vmla.f32	s2, s27, s17
	vmla.f32	s15, s27, s18
.LBE33212:
.LBE33295:
	ldr	r3, [sp, #24]
.LBB33296:
.LBB33213:
	vmul.f32	s15, s15, s19
.LBE33213:
.LBE33296:
	cmp	r3, #0
.LBB33297:
.LBB33214:
	vmul.f32	s2, s2, s19
.LBE33214:
.LBE33297:
	beq	.L18261
	add	r3, sp, #168
	ldr	r2, [r3, r6, lsl #2]
	add	r3, sp, #104
	str	r3, [sp]
	add	r3, sp, #116
	str	r3, [sp, #12]
	add	r3, sp, #112
	str	r3, [sp, #8]
	add	r3, sp, #108
	vmov.f32	s1, s28
	str	r3, [sp, #4]
	add	r1, sp, #96
	vmov.f32	s0, s21
	mov	r3, #0
	mov	r0, r8
	vstr.32	s15, [sp, #104]
	vstr.32	s2, [sp, #112]
	vstr.32	s23, [sp, #108]
	vstr.32	s22, [sp, #116]
	bl	palDrawFrom
.LVL18565:
	vldr.32	s15, [sp, #104]
.LVL18566:
	mov	r1, r0
	vldr.32	s1, [sp, #108]
.LVL18567:
	vldr.32	s2, [sp, #112]
.LVL18568:
	vldr.32	s3, [sp, #116]
.LVL18569:
.L18262:
	ldrd	r2, [sp, #32]
	add	r0, sp, #152
	str	r0, [sp]
	vmov.f32	s0, s15
	mov	r0, r8
	bl	emitQuad
.LVL18570:
	mov	r3, #0
	ldr	r2, [sp, #40]
	str	r3, [r2, #544]
.LVL18571:
.L18256:
.LBE33311:
	ldr	r3, [sp, #28]
	add	r5, r5, #1
.LVL18572:
	cmp	r3, r5
	add	r6, r6, #1
.LVL18573:
	blt	.L18312
.LVL18574:
.L18264:
.LBB33312:
	ldr	r4, [r9, #20]
	ldr	r3, [sp, #20]
	ldr	r7, [r9, #28]
	mla	r4, r4, r3, r5
	cmp	r6, #63
	rsb	r4, r4, r4, lsl #4
	add	r4, r7, r4, lsl #2
.LVL18575:
	bls	.L18313
.L18254:
.LVL18576:
	ldrb	r3, [r4, #41]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18256
	mov	r3, #0
	str	r3, [sp, #24]
	b	.L18255
.LVL18577:
.L18312:
.LBE33312:
.LBE33203:
	ldr	r3, [sp, #20]
	ldr	r2, [sp, #64]
	add	r3, r3, #1
	ldr	r4, [sp, #76]
.LVL18578:
	cmp	r2, r3
	ldr	r2, [sp, #92]
	vmov.f32	s16, s29
	vldr.32	s9, [sp, #72]
	vldr.32	s18, [sp, #80]
	vldr.32	s10, [sp, #84]
	vldr.32	s17, [sp, #88]
	vldr.32	s29, [sp, #68]
.LVL18579:
	add	r4, r4, r2
.LVL18580:
	bge	.L18253
.LVL18581:
.L18226:
.LBE33202:
	add	sp, sp, #428
	@ sp needed
	vldm	sp!, {d8-d15}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL18582:
.L18228:
.LBB33315:
.LBI33315:
.LBB33316:
	add	r2, r0, #24576
	ldrb	r2, [r2, #1464]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18266
	add	r2, r0, #28672
	ldrb	r2, [r2, #480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18266
	add	r0, r0, #728
.LVL18583:
	bl	CtrTextures_roomThrashing
.LVL18584:
	subs	r4, r0, #0
	bne	.L18314
	mov	r0, fp
	add	r1, sp, #96
.LVL18585:
	bl	palPlanFor
.LVL18586:
	subs	r3, r0, #0
	str	r3, [sp, #20]
.LBE33316:
.LBE33315:
	ldr	r3, [fp, #736]
.LBB33320:
.LBB33317:
	beq	.L18230
	ldrb	r2, [sp, #100]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18233
	ldrb	r2, [sp, #102]	@ zero_extendqisi2
	cmp	r2, #0
	strne	r4, [sp, #20]
	bne	.L18230
.L18233:
	ldrb	r2, [sp, #101]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18230
	ldrb	r2, [sp, #103]	@ zero_extendqisi2
	cmp	r2, #0
	ldr	r2, [sp, #20]
	movne	r2, #0
	str	r2, [sp, #20]
.LVL18587:
.L18230:
.LBE33317:
.LBE33320:
	sub	r3, r9, r3
	asr	r2, r3, #2
	ldr	r3, .L18318+12
	ldr	lr, [r9, #20]
	mul	r3, r3, r2
	cmp	lr, #1
	str	r3, [sp, #24]
.LVL18588:
	bne	.L18235
.L18307:
	ldr	r3, [r9, #24]
.LVL18589:
	cmp	r3, #1
	bne	.L18235
.LBB33321:
	vdiv.f32	s18, s16, s28
	vdiv.f32	s17, s25, s21
	vdiv.f32	s16, s24, s21
.LVL18590:
	vdiv.f32	s19, s29, s28
	ldr	r1, [sp, #20]
	vstr.32	s17, [sp, #120]
	cmp	r1, #0
	vstr.32	s18, [sp, #136]
	vstr.32	s16, [sp, #152]
	vstr.32	s19, [sp, #168]
.LBE33321:
.LBB33334:
.LBB33318:
	add	r4, fp, #728
.LBE33318:
.LBE33334:
.LBB33335:
	beq	.L18236
	mov	r5, #0
	vmov.f32	s5, s19
	vmov.f32	s4, s16
	vmov.f32	s3, s18
	vmov.f32	s2, s17
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	mov	r0, fp
	ldr	r3, [sp, #24]
	add	r2, sp, #96
	str	r5, [sp]
	bl	palReadyCopy
.LVL18591:
	subs	r6, r0, #0
	bne	.L18315
.LVL18592:
.L18236:
	mov	r0, r4
	mov	r4, #0
	mov	r1, r9
	mov	r3, r4
	mov	r2, r4
	str	r4, [sp, #4]
	str	r4, [sp]
	bl	CtrTextures_ensureTiles
.LVL18593:
	ldr	r5, [r9, #28]
	ldrb	r3, [r5, #41]	@ zero_extendqisi2
	cmp	r3, r4
	beq	.L18226
.LVL18594:
.LBB33322:
.LBI33322:
.LBB33323:
	add	r3, fp, #24576
	ldrb	r3, [r3, #1464]	@ zero_extendqisi2
	cmp	r3, r4
	bne	.L18316
.LVL18595:
.L18239:
.LBB33324:
.LBI33324:
.LBB33325:
.LBB33326:
.LBI33326:
.LBB33327:
	ldr	r1, [r5, #52]
	cmp	r1, #0
	moveq	r1, r5
.LVL18596:
.L18237:
.LBE33327:
.LBE33326:
.LBE33325:
.LBE33324:
.LBE33323:
.LBE33322:
	ldr	r0, [sp, #528]
	mov	r3, r10
	mov	r2, r8
	str	r0, [sp]
	vmov.f32	s3, s19
	vmov.f32	s2, s16
	vmov.f32	s1, s18
	vmov.f32	s0, s17
	mov	r0, fp
	bl	emitQuad
.LVL18597:
	mov	r2, #0
	add	r3, fp, #28672
	str	r2, [r3, #544]
	b	.L18226
.LVL18598:
.L18257:
.LBE33335:
.LBB33336:
.LBB33314:
.LBB33313:
	add	r3, sp, #152
	add	r2, sp, #120
	str	r3, [sp, #4]
	add	r3, sp, #136
	vmov.f32	s1, s30
	vmov.f32	s0, s18
	mov	r1, fp
	mov	r0, r10
	str	r2, [sp, #32]
	str	r3, [sp, #36]
	str	r3, [sp]
	mov	r3, r2
	ldr	r2, [sp, #528]
	bl	quadPoint
.LVL18599:
	add	r3, sp, #156
	str	r3, [sp, #4]
	add	r3, sp, #140
	vmov.f32	s0, s17
	mov	r1, fp
	mov	r0, r10
	ldr	r2, [sp, #528]
	str	r3, [sp]
	add	r3, sp, #124
	bl	quadPoint
.LVL18600:
	add	r3, sp, #160
	str	r3, [sp, #4]
	add	r3, sp, #144
	vmov.f32	s0, s17
	mov	r1, fp
	mov	r0, r10
	ldr	r2, [sp, #528]
	str	r3, [sp]
	vmov.f32	s1, s31
	add	r3, sp, #128
	bl	quadPoint
.LVL18601:
	add	r3, sp, #164
	str	r3, [sp, #4]
	add	r3, sp, #148
	str	r3, [sp]
	vmov.f32	s0, s18
	mov	r1, fp
	mov	r0, r10
	ldr	r2, [sp, #528]
	add	r3, sp, #132
	bl	quadPoint
.LVL18602:
	b	.L18258
.L18261:
.LBB33298:
.LBB33299:
	add	r3, r8, #24576
	ldrb	r3, [r3, #1464]	@ zero_extendqisi2
.LBE33299:
.LBE33298:
	ldr	r2, [sp, #20]
.LBB33307:
.LBB33304:
	cmp	r3, #0
.LBE33304:
.LBE33307:
	ldr	r3, [r9, #20]
.LBB33308:
.LBB33215:
	vmoveq.f32	s3, s22
	vmoveq.f32	s1, s23
.LBE33215:
.LBE33308:
	mla	r2, r3, r2, r5
.LVL18603:
.LBB33309:
.LBI33298:
.LBB33305:
	bne	.L18317
.LVL18604:
.L18263:
.LBB33300:
.LBI33300:
.LBB33301:
	rsb	r3, r2, r2, lsl #4
	add	r7, r7, r3, lsl #2
.LVL18605:
.LBB33302:
.LBI33302:
.LBB33303:
	ldr	r1, [r7, #52]
	cmp	r1, #0
	moveq	r1, r7
	b	.L18262
.LVL18606:
.L18311:
.LBE33303:
.LBE33302:
.LBE33301:
.LBE33300:
.LBE33305:
.LBE33309:
	ldr	r3, .L18318+16
	ldrb	r3, [r3]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18260
	b	.L18259
.LVL18607:
.L18317:
.LBB33310:
.LBB33306:
	add	r3, sp, #104
.LVL18608:
	str	r3, [sp]
	add	r3, sp, #116
.LVL18609:
	str	r3, [sp, #12]
	add	r3, sp, #112
.LVL18610:
	str	r3, [sp, #8]
	add	r3, sp, #108
.LVL18611:
	mov	r1, r9
	str	r3, [sp, #4]
	mov	r0, r8
	mov	r3, r4
.LVL18612:
	vstr.32	s15, [sp, #104]
	vstr.32	s2, [sp, #112]
	str	r2, [sp, #24]
	vstr.32	s23, [sp, #108]
	vstr.32	s22, [sp, #116]
	bl	palTileTexSlow
.LVL18613:
	cmp	r4, r0
	vldr.32	s15, [sp, #104]
.LVL18614:
	mov	r1, r0
	vldr.32	s1, [sp, #108]
.LVL18615:
	vldr.32	s2, [sp, #112]
.LVL18616:
	vldr.32	s3, [sp, #116]
.LVL18617:
	ldr	r2, [sp, #24]
	ldreq	r7, [r9, #28]
	bne	.L18262
	b	.L18263
.LVL18618:
.L18309:
.LBE33306:
.LBE33310:
.LBE33313:
.LBE33314:
.LBE33336:
.LBB33337:
	mov	r2, r1
	str	lr, [sp, #48]
	mla	r1, lr, r3, r6
	str	r10, [sp, #84]
	vmul.f32	s13, s18, s17
	vmul.f32	s23, s27, s20
.LBE33337:
	mov	r6, r2
.LVL18619:
	mov	r7, r2
	vmov.f32	s30, s18
	mov	lr, r3
	vstr.32	s17, [sp, #68]
	mov	r10, r5
.LVL18620:
	str	r3, [sp, #56]
	str	r4, [sp, #72]
	str	ip, [sp, #52]
	str	r9, [sp, #76]
	str	r8, [sp, #80]
.LVL18621:
.L18244:
.LBB33350:
.LBB33338:
.LBB33339:
.LBB33340:
.LBB33341:
.LBB33342:
	vmov	s15, lr	@ int
	vcvt.f32.s32	s15, s15
	vmul.f32	s15, s15, s28
	vadd.f32	s14, s15, s28
	vcmpe.f32	s9, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s29
	vsub.f32	s12, s16, s15
	vmovgt.f32	s15, s9
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s14, s29
	vsub.f32	s11, s15, s16
	vcmpe.f32	s15, s14
	vmov.f32	s22, s12
	vsub.f32	s14, s14, s16
	vmrs	APSR_nzcv, FPSCR
	vmla.f32	s22, s11, s13
	vmla.f32	s12, s14, s13
	movge	r8, #1
	vmov.f32	s17, s23
	mov	r4, r2
	vmov.f32	s23, s16
	vmul.f32	s22, s22, s10
	vmov.f32	s16, s19
.LVL18622:
	vmul.f32	s18, s12, s10
	movlt	r8, #0
	vmov.f32	s31, s9
	vstr.32	s10, [sp, #44]
	vmov.f32	s19, s13
.LBE33342:
.LBE33341:
.LBE33340:
	ldr	r5, [sp, #60]
.LBB33349:
	sub	r9, r1, r2
	str	r2, [sp, #32]
	str	r1, [sp, #36]
	str	lr, [sp, #40]
.LVL18623:
.L18248:
.LBB33346:
.LBI33341:
.LBB33343:
	vmov	s15, r5	@ int
	vcvt.f32.s32	s2, s15
	vmul.f32	s2, s2, s21
.LVL18624:
	vadd.f32	s15, s2, s21
.LVL18625:
	vcmpe.f32	s24, s2
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s26
	vmovle.f32	s14, s2
	vmovgt.f32	s14, s24
.LVL18626:
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s15, s26
.LVL18627:
	vcmpe.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, r8
	orrge	r3, r8, #1
	cmp	r3, #0
.LBE33343:
.LBE33346:
	add	r2, r9, r4
.LBB33347:
.LBB33344:
	bne	.L18246
	vsub.f32	s2, s25, s2
.LVL18628:
.LBE33344:
.LBE33347:
.LBB33348:
.LBB33345:
	vsub.f32	s15, s15, s25
.LVL18629:
	vsub.f32	s14, s14, s25
.LVL18630:
	vmov.f32	s4, s2
	vmla.f32	s2, s14, s17
.LVL18631:
	vmla.f32	s4, s15, s17
.LVL18632:
.LBE33345:
.LBE33348:
	ldr	r3, [sp, #24]
	ldr	r1, [sp, #20]
	str	r2, [sp]
	vmov.f32	s5, s18
	add	r2, sp, #96
	vmov.f32	s3, s22
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	mov	r0, fp
	vmul.f32	s4, s4, s16
	vmul.f32	s2, s2, s16
	bl	palReadyCopy
.LVL18633:
	mov	r2, #1
	cmp	r0, #0
	add	r3, sp, #168
	str	r0, [r3, r4, lsl #2]
	sub	r3, r4, #32
	lsl	r3, r2, r3
	rsb	r1, r4, #32
	orr	r3, r3, r2, lsr r1
	orr	r2, r6, r2, lsl r4
	movne	r6, r2
.LVL18634:
	orrne	r7, r3, r7
.LVL18635:
.L18246:
.LBE33349:
	add	r5, r5, #1
.LVL18636:
	cmp	r10, r5
	add	r4, r4, #1
.LVL18637:
	bge	.L18248
.LBE33339:
	ldr	lr, [sp, #40]
	ldr	r3, [sp, #64]
	add	lr, lr, #1
	ldr	r2, [sp, #32]
	cmp	r3, lr
	ldr	r3, [sp, #52]
	ldr	r1, [sp, #36]
	add	r2, r2, r3
.LVL18638:
	ldr	r3, [sp, #48]
	vmov.f32	s13, s19
	vmov.f32	s9, s31
	vmov.f32	s19, s16
	vldr.32	s10, [sp, #44]
	vmov.f32	s16, s23
	add	r1, r1, r3
	vmov.f32	s23, s17
.LVL18639:
	bge	.L18244
.LVL18640:
	vmov.f32	s18, s30
	vldr.32	s17, [sp, #68]
	strd	r6, [sp, #48]
	ldr	r3, [sp, #56]
	ldr	r4, [sp, #72]
	ldr	r9, [sp, #76]
	ldr	r8, [sp, #80]
	ldr	r10, [sp, #84]
.LVL18641:
	b	.L18249
.LVL18642:
.L18266:
.LBE33338:
.LBE33350:
.LBB33351:
.LBB33319:
	str	r2, [sp, #20]
	b	.L18230
.LVL18643:
.L18314:
	mov	r3, #0
	str	r3, [sp, #20]
.LBE33319:
.LBE33351:
	ldr	r3, [fp, #736]
	b	.L18230
.LVL18644:
.L18310:
	ldr	r1, [sp, #528]
	ldrb	r0, [r1, #1]	@ zero_extendqisi2
	ldrb	r1, [r1, #5]	@ zero_extendqisi2
	cmp	r1, r0
	bne	.L18250
	ldr	r0, [sp, #528]
	ldr	ip, [sp, #528]
	ldrb	r0, [r0, #2]	@ zero_extendqisi2
	ldrb	ip, [ip, #6]	@ zero_extendqisi2
	cmp	ip, r0
	bne	.L18250
	ldr	ip, [sp, #528]
	ldrb	lr, [ip, #3]	@ zero_extendqisi2
	ldrb	ip, [ip, #7]	@ zero_extendqisi2
	cmp	ip, lr
	bne	.L18250
	ldr	ip, [sp, #528]
	ldrb	ip, [ip, #8]	@ zero_extendqisi2
	cmp	ip, r2
	bne	.L18250
	ldr	r2, [sp, #528]
	ldrb	r5, [r2, #9]	@ zero_extendqisi2
	cmp	r5, r1
	bne	.L18250
	ldrb	r2, [r2, #10]	@ zero_extendqisi2
	cmp	r2, r0
	bne	.L18250
	ldr	r2, [sp, #528]
	ldrb	r2, [r2, #11]	@ zero_extendqisi2
	cmp	r2, lr
	bne	.L18250
	ldr	r2, [sp, #528]
	ldrb	r2, [r2, #12]	@ zero_extendqisi2
	cmp	r2, ip
	bne	.L18250
	ldr	r2, [sp, #528]
	ldrb	r2, [r2, #13]	@ zero_extendqisi2
	cmp	r2, r5
	bne	.L18250
	ldr	r2, [sp, #528]
	ldrb	r2, [r2, #14]	@ zero_extendqisi2
	cmp	r2, r0
	bne	.L18250
	ldr	r2, [sp, #528]
	ldrb	ip, [r2, #15]	@ zero_extendqisi2
	sub	ip, ip, lr
	clz	ip, ip
	lsr	ip, ip, #5
	b	.L18252
.LVL18645:
.L18308:
	ldr	r2, [sp, #28]
	ldr	r1, [sp, #60]
	sub	r4, r2, r1
	b	.L18243
.LVL18646:
.L18315:
.LBB33352:
	vldr.64	d7, .L18320	@ int
	mov	r1, r9
	mov	r0, r4
.LVL18647:
	mov	r3, r5
	mov	r2, r5
	vstr.64	d7, [sp, #8]	@ int
	str	r5, [sp, #4]
	str	r5, [sp]
	bl	CtrTextures_ensureTilesBut
.LVL18648:
	add	r0, sp, #168
	str	r0, [sp, #12]
	add	r0, sp, #152
	str	r0, [sp, #8]
	add	r0, sp, #136
	str	r0, [sp, #4]
	add	r0, sp, #120
	add	r1, sp, #96
	str	r0, [sp]
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	mov	r3, r5
	mov	r2, r6
	mov	r0, fp
	bl	palDrawFrom
.LVL18649:
	vldr.32	s17, [sp, #120]
	mov	r1, r0
.LVL18650:
	vldr.32	s18, [sp, #136]
	vldr.32	s16, [sp, #152]
	vldr.32	s19, [sp, #168]
	b	.L18237
.LVL18651:
.L18316:
.LBB33331:
.LBB33328:
	add	r3, sp, #168
.LVL18652:
	str	r3, [sp, #12]
	add	r3, sp, #152
.LVL18653:
	str	r3, [sp, #8]
	add	r3, sp, #136
.LVL18654:
	str	r3, [sp, #4]
	add	r3, sp, #120
.LVL18655:
	mov	r1, r9
	str	r3, [sp]
	mov	r2, r4
	mov	r3, r5
.LVL18656:
	mov	r0, fp
	bl	palTileTexSlow
.LVL18657:
	cmp	r5, r0
.LBE33328:
.LBE33331:
	vldr.32	s17, [sp, #120]
.LBB33332:
.LBB33329:
	mov	r1, r0
.LVL18658:
.LBE33329:
.LBE33332:
	vldr.32	s18, [sp, #136]
	vldr.32	s16, [sp, #152]
	vldr.32	s19, [sp, #168]
.LBB33333:
.LBB33330:
	bne	.L18237
	ldr	r5, [r9, #28]
.LVL18659:
	b	.L18239
.L18321:
	.align	3
.L18320:
	.word	1
	.word	0
.LBE33330:
.LBE33333:
.LBE33352:
.LFE558:
	.size	emitPageTiles, .-emitPageTiles
@@ n3ds ordinary
emitPageTiles:
.LVL17090:
.LFB558:
	@ args = 4, pretend = 0, frame = 416
	@ frame_needed = 0, uses_anonymous_args = 0
	vldr.32	s15, [r1, #12]	@ int
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11, d12, d13, d14, d15}
	vcvt.f32.s32	s21, s15
	vldr.32	s15, [r1, #16]	@ int
	mov	r10, r3
	ldr	r3, [r0, #736]
.LVL17091:
	sub	sp, sp, #436
	cmp	r3, r1
	mov	r9, r1
	vmov.f32	s25, s0
	vmov.f32	s16, s1
	vmov.f32	s24, s2
	vmov.f32	s29, s3
	mov	fp, r2
	vcvt.f32.s32	s28, s15
	str	r0, [sp, #20]
	bhi	.L16725
	ldr	r2, [r0, #740]
.LVL17092:
	add	r2, r2, r2, lsl #2
	add	r2, r2, r2, lsl #2
	add	r2, r3, r2, lsl #2
	cmp	r1, r2
	bcc	.L16726
.L16725:
.LBB30118:
.LBB30119:
	mov	r3, #0
.LBE30119:
.LBE30118:
	ldr	lr, [r9, #20]
	mvn	r8, #0
.LVL17093:
	cmp	lr, #1
.LBB30126:
.LBB30120:
	str	r3, [sp, #24]
.LBE30120:
.LBE30126:
	beq	.L16806
.LVL17094:
.L16733:
	vsub.f32	s27, s24, s25
.LVL17095:
	vsub.f32	s18, s29, s16
.LVL17096:
	vcmp.f32	s27, #0
	vmrs	APSR_nzcv, FPSCR
	vcmp.f32	s18, #0
	moveq	r3, #1
	movne	r3, #0
	vmrs	APSR_nzcv, FPSCR
	orreq	r3, r3, #1
	cmp	r3, #0
	bne	.L16724
	vcmpe.f32	s24, s25
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s29, s16
	vmovle.f32	s26, s25
	vmovgt.f32	s26, s24
	vldr.32	s15, .L16818
	vmovgt.f32	s24, s25
.LVL17097:
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s13, s26, s15
	vmovle.f32	s9, s29
	vmovgt.f32	s9, s16
.LVL17098:
	vdiv.f32	s14, s24, s21
	vmovle.f32	s29, s16
.LVL17099:
	vdiv.f32	s12, s13, s21
	vsub.f32	s15, s29, s15
	vcvt.s32.f32	s14, s14
	vdiv.f32	s13, s9, s28
	vstr.32	s14, [sp, #64]	@ int
	vdiv.f32	s14, s15, s28
	vcvt.s32.f32	s15, s12
	vstr.32	s15, [sp, #32]	@ int
.LVL17100:
	vcvt.s32.f32	s15, s13
.LVL17101:
	ldr	r3, [sp, #64]
	ldr	r2, [sp, #32]
	bic	r3, r3, r3, asr #31
	str	r3, [sp, #64]
	vmov	r3, s15	@ int
	vcvt.s32.f32	s15, s14
	cmp	lr, r2
	vstr.32	s15, [sp, #68]	@ int
.LVL17102:
	suble	r2, lr, #1
	ldr	r1, [sp, #68]
	strle	r2, [sp, #32]
.LVL17103:
	ldr	r2, [r9, #24]
	bic	r3, r3, r3, asr #31
.LVL17104:
	cmp	r2, r1
	suble	r2, r2, #1
	strle	r2, [sp, #68]
	ldr	r1, [sp, #32]
	ldr	r2, [sp, #64]
	ldr	r0, [sp, #68]
	cmp	r3, r0
	cmple	r2, r1
	movgt	r1, #1
	movle	r1, #0
	bgt	.L16724
.LVL17105:
	vldr.32	s15, .L16818+4
.LVL17106:
	ldr	r2, [sp, #24]
	vdiv.f32	s10, s15, s28
	cmp	r2, #0
	vdiv.f32	s19, s15, s21
	vdiv.f32	s20, s15, s27
	vdiv.f32	s17, s15, s18
	beq	.L16807
	ldr	r5, [sp, #32]
	ldr	r6, [sp, #64]
	ldr	r2, [sp, #68]
	sub	r4, r5, r6
	sub	r2, r2, r3
	add	r2, r2, #1
	add	ip, r4, #1
	mul	r2, r2, ip
	cmp	r2, #64
	ble	.L16808
.L16741:
	mov	r2, #0
	str	r2, [sp, #52]
	str	r2, [sp, #56]
.LVL17107:
.L16747:
	ldr	r2, [sp, #52]
	ldr	r0, [sp, #20]
	str	r2, [sp, #8]
	ldr	r2, [sp, #56]
	mov	r1, r9
	str	r2, [sp, #12]
	ldr	r2, [sp, #68]
	add	r0, r0, #728
	str	r2, [sp, #4]
	ldr	r2, [sp, #32]
	vstr.32	s10, [sp, #36]	@ int
	str	r2, [sp]
	ldr	r2, [sp, #64]
	vstr.32	s9, [sp, #28]	@ int
	str	r3, [sp, #24]
	bl	CtrTextures_ensureTilesBut
.LVL17108:
	ldr	r3, [sp, #536]
	vldr.32	s9, [sp, #28]	@ int
	ldrb	r1, [r3]	@ zero_extendqisi2
	ldrb	r2, [r3, #4]	@ zero_extendqisi2
	vldr.32	s10, [sp, #36]	@ int
	cmp	r2, r1
	ldr	r3, [sp, #24]
	beq	.L16809
.L16748:
	mov	ip, #0
.L16750:
.LVL17109:
.LBB30127:
	add	r2, r4, #1
	str	r2, [sp, #96]
.LBB30128:
.LBB30129:
	ldr	r2, [sp, #20]
	mov	r8, r10
.LVL17110:
	add	r4, r2, #20736
	mov	r10, fp
	str	r4, [sp, #100]
	mov	fp, r9
	mov	r4, #0
	str	ip, [sp, #60]
.LVL17111:
.L16751:
.LBE30129:
.LBB30238:
.LBB30130:
.LBB30131:
	vmov	s15, r3	@ int
	vcvt.f32.s32	s15, s15
	vmul.f32	s15, s15, s28
	vadd.f32	s14, s15, s28
	vcmpe.f32	s9, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s29
	vsub.f32	s22, s16, s15
	vmovgt.f32	s15, s9
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s14, s29
	vsub.f32	s12, s15, s16
	vsub.f32	s13, s14, s16
	vcmpe.f32	s15, s14
	vmov.f32	s23, s22
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s30, s12, s17
	vmul.f32	s31, s13, s17
.LBE30131:
.LBE30130:
	ldr	r2, [sp, #100]
.LBB30142:
.LBB30132:
	vmla.f32	s23, s18, s30
.LBE30132:
.LBE30142:
	add	r2, r2, #220
	str	r2, [sp, #48]
.LBB30143:
.LBB30133:
	vmla.f32	s22, s18, s31
	movge	r2, #1
	movlt	r2, #0
	vstr.32	s29, [sp, #72]
	mov	r6, r4
	vmul.f32	s23, s23, s10
	vmul.f32	s22, s22, s10
	vstr.32	s9, [sp, #76]
	vstr.32	s18, [sp, #84]
	vstr.32	s10, [sp, #88]
	vstr.32	s17, [sp, #92]
	vmov.f32	s29, s16
.LBE30133:
.LBE30143:
.LBE30238:
	ldr	r5, [sp, #64]
.LBB30239:
.LBB30144:
.LBB30134:
	str	r2, [sp, #44]
	str	r4, [sp, #80]
	str	r3, [sp, #24]
	b	.L16762
.L16819:
	.align	2
.L16818:
	.word	981668463
	.word	1065353216
	.word	.LANCHOR9
	.word	-1030792151
.LVL17112:
.L16812:
.LBE30134:
.LBE30144:
	ldr	r3, [sp, #52]
	ldr	r1, [sp, #56]
	rsb	r2, r6, #32
	lsr	r3, r3, r6
	orr	r3, r3, r1, lsl r2
	sub	r2, r6, #32
	orr	r3, r3, r1, lsr r2
	tst	r3, #1
	beq	.L16752
	mov	r3, #1
	str	r3, [sp, #28]
.L16753:
.LVL17113:
.LBB30145:
.LBI30130:
.LBB30135:
	vmov	s15, r5	@ int
	vcvt.f32.s32	s2, s15
	vmul.f32	s16, s2, s21
.LVL17114:
	vadd.f32	s17, s16, s21
.LVL17115:
	vcmpe.f32	s24, s16
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s26
	vmovle.f32	s18, s16
	vmovgt.f32	s18, s24
.LVL17116:
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s17, s26
.LVL17117:
	vcmpe.f32	s18, s17
	vmrs	APSR_nzcv, FPSCR
	ldr	r3, [sp, #44]
	orrge	r3, r3, #1
	cmp	r3, #0
	bne	.L16754
	vsub.f32	s15, s18, s25
	vsub.f32	s17, s17, s25
.LVL17118:
.LBE30135:
.LBE30145:
	ldr	r3, [sp, #60]
.LBB30146:
.LBB30136:
	vmul.f32	s18, s15, s20
.LVL17119:
.LBE30136:
.LBE30146:
	cmp	r3, #0
.LBB30147:
.LBB30137:
	vmul.f32	s17, s17, s20
.LVL17120:
.LBE30137:
.LBE30147:
	beq	.L16755
.LVL17121:
.LBB30148:
.LBI30148:
.LBB30149:
	vldr.32	s15, [r10]
	vldr.32	s10, [r10, #4]
	vldr.32	s14, [r8]
	vsub.f32	s10, s10, s15
	vmov.f32	s8, s15
	vldr.32	s5, [r8, #4]
	vmla.f32	s8, s18, s10
.LVL17122:
.LBE30149:
.LBE30148:
.LBB30161:
.LBB30162:
	vmla.f32	s15, s17, s10
.LBE30162:
.LBE30161:
.LBB30175:
.LBB30150:
	vldr.32	s9, [r10, #12]
	vsub.f32	s5, s5, s14
.LBE30150:
.LBE30175:
.LBB30176:
.LBB30163:
	vmov.f32	s10, s14
.LBE30163:
.LBE30176:
.LBB30177:
.LBB30151:
	vldr.32	s6, [r10, #8]
.LBE30151:
.LBE30177:
.LBB30178:
.LBB30164:
	vmla.f32	s10, s17, s5
.LBE30164:
.LBE30178:
.LBB30179:
.LBB30152:
	vmla.f32	s14, s18, s5
.LVL17123:
	vldr.32	s11, [r8, #12]
	vsub.f32	s6, s6, s9
.LVL17124:
	vmov.f32	s5, s9
	vldr.32	s7, [r8, #8]
	vmla.f32	s5, s18, s6
.LVL17125:
	vsub.f32	s7, s7, s11
.LVL17126:
.LBE30152:
.LBE30179:
.LBB30180:
.LBB30165:
	vmla.f32	s9, s17, s6
.LBE30165:
.LBE30180:
.LBB30181:
.LBB30153:
	vmov.f32	s6, s11
.LBE30153:
.LBE30181:
.LBB30182:
.LBB30166:
	vmla.f32	s11, s17, s7
.LVL17127:
.LBE30166:
.LBE30182:
.LBB30183:
.LBB30154:
	vmla.f32	s6, s18, s7
.LVL17128:
.LBE30154:
.LBE30183:
.LBB30184:
.LBB30167:
	vsub.f32	s11, s11, s10
.LBE30167:
.LBE30184:
.LBB30185:
.LBB30155:
	vsub.f32	s7, s6, s14
.LBE30155:
.LBE30185:
.LBB30186:
.LBB30168:
	vmov.f32	s6, s10
.LVL17129:
.LBE30168:
.LBE30186:
.LBB30187:
.LBB30156:
	vsub.f32	s5, s5, s8
.LVL17130:
.LBE30156:
.LBE30187:
.LBB30188:
.LBB30169:
	vmla.f32	s6, s30, s11
.LBE30169:
.LBE30188:
.LBB30189:
.LBB30190:
	vmla.f32	s10, s31, s11
.LBE30190:
.LBE30189:
.LBB30196:
.LBB30197:
	vmov.f32	s11, s8
.LBE30197:
.LBE30196:
.LBB30202:
.LBB30157:
	vmla.f32	s8, s30, s5
.LVL17131:
.LBE30157:
.LBE30202:
.LBB30203:
.LBB30198:
	vmla.f32	s11, s31, s5
.LVL17132:
.LBE30198:
.LBE30203:
.LBB30204:
.LBB30158:
	vmov.f32	s5, s14
.LBE30158:
.LBE30204:
.LBB30205:
.LBB30170:
	vsub.f32	s9, s9, s15
.LBE30170:
.LBE30205:
.LBB30206:
.LBB30159:
	vmla.f32	s5, s30, s7
.LBE30159:
.LBE30206:
.LBB30207:
.LBB30199:
	vmla.f32	s14, s31, s7
.LVL17133:
.LBE30199:
.LBE30207:
.LBB30208:
.LBB30191:
	vmov.f32	s7, s15
.LBE30191:
.LBE30208:
.LBB30209:
.LBB30171:
	vmla.f32	s15, s30, s9
.LBE30171:
.LBE30209:
.LBB30210:
.LBB30192:
	vmla.f32	s7, s31, s9
.LBE30192:
.LBE30210:
.LBB30211:
.LBB30172:
	vstr.32	s6, [sp, #148]
.LBE30172:
.LBE30211:
.LBB30212:
.LBB30160:
	vstr.32	s8, [sp, #128]
	vstr.32	s5, [sp, #144]
.LVL17134:
.LBE30160:
.LBE30212:
.LBB30213:
.LBI30161:
.LBB30173:
.LBE30173:
.LBE30213:
.LBB30214:
.LBB30193:
	vstr.32	s10, [sp, #152]
.LBE30193:
.LBE30214:
.LBB30215:
.LBB30200:
	vstr.32	s11, [sp, #140]
	vstr.32	s14, [sp, #156]
.LBE30200:
.LBE30215:
.LBB30216:
.LBB30194:
	vstr.32	s7, [sp, #136]
.LBE30194:
.LBE30216:
.LBB30217:
.LBB30174:
	vstr.32	s15, [sp, #132]
.LVL17135:
.LBE30174:
.LBE30217:
.LBB30218:
.LBI30189:
.LBB30195:
.LBE30195:
.LBE30218:
.LBB30219:
.LBI30196:
.LBB30201:
.LBE30201:
.LBE30219:
	ldr	r3, [sp, #536]
	ldr	r0, [r3]	@ unaligned
	add	r3, sp, #144
	str	r3, [sp, #40]
	add	r3, sp, #128
	str	r0, [sp, #172]
	str	r3, [sp, #36]
	str	r0, [sp, #168]
	str	r0, [sp, #164]
	str	r0, [sp, #160]
.L16756:
	ldr	r3, [sp, #20]
	ldr	r2, [sp, #48]
	add	r9, r3, #28672
	ldr	r3, [r9, #988]
	cmp	r3, r2
	beq	.L16810
.L16757:
	ldr	r3, .L16818+8
	ldrb	r3, [r3, #1]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L16758
.LVL17136:
.LBB30220:
.LBI30220:
.LBB30221:
	ldr	r0, [sp, #20]
	add	r3, r0, #12288
	ldrb	r3, [r3, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L16758
	ldr	r2, [sp, #40]
	ldr	r1, [sp, #36]
	bl	quadOutsideView.part.0
.LVL17137:
.LBE30221:
.LBE30220:
	cmp	r0, #0
	bne	.L16754
.L16758:
	vsub.f32	s2, s25, s16
.LBB30222:
.LBB30138:
	vmov.f32	s15, s2
	vmla.f32	s2, s27, s17
	vmla.f32	s15, s27, s18
.LBE30138:
.LBE30222:
	ldr	r3, [sp, #28]
.LBB30223:
.LBB30139:
	vmul.f32	s15, s15, s19
.LBE30139:
.LBE30223:
	cmp	r3, #0
.LBB30224:
.LBB30140:
	vmul.f32	s2, s2, s19
.LBE30140:
.LBE30224:
	beq	.L16759
	add	r3, sp, #176
	ldr	r2, [r3, r6, lsl #2]
	add	r3, sp, #112
	str	r3, [sp]
	add	r3, sp, #124
	str	r3, [sp, #12]
	add	r3, sp, #120
	str	r3, [sp, #8]
	add	r3, sp, #116
	vmov.f32	s1, s28
	str	r3, [sp, #4]
	add	r1, sp, #104
	vmov.f32	s0, s21
	mov	r3, #0
	ldr	r0, [sp, #20]
	vstr.32	s15, [sp, #112]
	vstr.32	s2, [sp, #120]
	vstr.32	s23, [sp, #116]
	vstr.32	s22, [sp, #124]
	bl	palDrawFrom
.LVL17138:
	vldr.32	s15, [sp, #112]
.LVL17139:
	mov	r1, r0
	vldr.32	s1, [sp, #116]
.LVL17140:
	vldr.32	s2, [sp, #120]
.LVL17141:
	vldr.32	s3, [sp, #124]
.LVL17142:
.L16760:
	ldrd	r2, [sp, #36]
	add	r0, sp, #160
	str	r0, [sp]
	vmov.f32	s0, s15
	ldr	r0, [sp, #20]
	bl	emitQuad
.LVL17143:
	mov	r3, #0
	str	r3, [r9, #544]
.LVL17144:
.L16754:
.LBE30239:
	ldr	r3, [sp, #32]
	add	r5, r5, #1
.LVL17145:
	cmp	r3, r5
	add	r6, r6, #1
.LVL17146:
	blt	.L16811
.LVL17147:
.L16762:
.LBB30240:
	ldr	r4, [fp, #20]
	ldr	r3, [sp, #24]
	ldr	r7, [fp, #28]
	mla	r4, r4, r3, r5
	cmp	r6, #63
	rsb	r4, r4, r4, lsl #4
	add	r4, r7, r4, lsl #2
.LVL17148:
	bls	.L16812
.L16752:
.LVL17149:
	ldrb	r3, [r4, #41]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L16754
	mov	r3, #0
	str	r3, [sp, #28]
	b	.L16753
.LVL17150:
.L16811:
.LBE30240:
.LBE30128:
	ldr	r3, [sp, #24]
	ldr	r2, [sp, #68]
	add	r3, r3, #1
	ldr	r4, [sp, #80]
.LVL17151:
	cmp	r2, r3
	ldr	r2, [sp, #96]
	vmov.f32	s16, s29
	vldr.32	s9, [sp, #76]
	vldr.32	s18, [sp, #84]
	vldr.32	s10, [sp, #88]
	vldr.32	s17, [sp, #92]
	vldr.32	s29, [sp, #72]
.LVL17152:
	add	r4, r4, r2
.LVL17153:
	bge	.L16751
.LVL17154:
.L16724:
.LBE30127:
	add	sp, sp, #436
	@ sp needed
	vldm	sp!, {d8-d15}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL17155:
.L16726:
.LBB30243:
.LBI30118:
.LBB30121:
	ldr	r1, [sp, #20]
.LVL17156:
	add	r2, r1, #24576
	ldrb	r2, [r2, #1464]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16764
	add	r2, r1, #28672
	ldrb	r2, [r2, #480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16764
	add	r0, r1, #728
.LVL17157:
	bl	CtrTextures_roomThrashing
.LVL17158:
	subs	r4, r0, #0
	bne	.L16813
	ldr	r5, [sp, #20]
	add	r1, sp, #104
.LVL17159:
	mov	r0, r5
	bl	palPlanFor
.LVL17160:
	subs	r3, r0, #0
	str	r3, [sp, #24]
.LBE30121:
.LBE30243:
	ldr	r3, [r5, #736]
.LBB30244:
.LBB30122:
	beq	.L16728
	ldrb	r2, [sp, #108]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16731
	ldrb	r2, [sp, #110]	@ zero_extendqisi2
	cmp	r2, #0
	strne	r4, [sp, #24]
	bne	.L16728
.L16731:
	ldrb	r2, [sp, #109]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16728
	ldrb	r2, [sp, #111]	@ zero_extendqisi2
	cmp	r2, #0
	ldr	r2, [sp, #24]
	movne	r2, #0
	str	r2, [sp, #24]
.LVL17161:
.L16728:
.LBE30122:
.LBE30244:
	sub	r8, r9, r3
	ldr	r3, .L16818+12
	asr	r8, r8, #2
	mul	r8, r3, r8
.L16817:
.LVL17162:
	ldr	lr, [r9, #20]
	cmp	lr, #1
	bne	.L16733
.L16806:
	ldr	r3, [r9, #24]
	cmp	r3, #1
	bne	.L16733
.LBB30245:
	vdiv.f32	s18, s16, s28
	vdiv.f32	s17, s25, s21
	vdiv.f32	s16, s24, s21
.LVL17163:
	vdiv.f32	s19, s29, s28
	ldr	r1, [sp, #24]
.LBE30245:
.LBB30258:
.LBB30123:
	ldr	r0, [sp, #20]
.LBE30123:
.LBE30258:
.LBB30259:
	cmp	r1, #0
	vstr.32	s17, [sp, #128]
	vstr.32	s18, [sp, #144]
	vstr.32	s16, [sp, #160]
	vstr.32	s19, [sp, #176]
.LBE30259:
.LBB30260:
.LBB30124:
	add	r4, r0, #728
.LBE30124:
.LBE30260:
.LBB30261:
	beq	.L16734
	mov	r5, #0
	vmov.f32	s5, s19
	vmov.f32	s4, s16
	vmov.f32	s3, s18
	vmov.f32	s2, s17
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	mov	r3, r8
	add	r2, sp, #104
	str	r5, [sp]
	bl	palReadyCopy
.LVL17164:
	subs	r6, r0, #0
	bne	.L16814
.LVL17165:
.L16734:
	mov	r0, r4
	mov	r4, #0
	mov	r1, r9
	mov	r3, r4
	mov	r2, r4
	str	r4, [sp, #4]
	str	r4, [sp]
	bl	CtrTextures_ensureTiles
.LVL17166:
	ldr	r5, [r9, #28]
	ldrb	r3, [r5, #41]	@ zero_extendqisi2
	cmp	r3, r4
	beq	.L16724
.LVL17167:
.LBB30246:
.LBI30246:
.LBB30247:
	ldr	r3, [sp, #20]
	add	r3, r3, #24576
	ldrb	r3, [r3, #1464]	@ zero_extendqisi2
	cmp	r3, r4
	bne	.L16815
.LVL17168:
.L16737:
.LBB30248:
.LBI30248:
.LBB30249:
.LBB30250:
.LBI30250:
.LBB30251:
	ldr	r1, [r5, #52]
	cmp	r1, #0
	moveq	r1, r5
.LVL17169:
.L16735:
.LBE30251:
.LBE30250:
.LBE30249:
.LBE30248:
.LBE30247:
.LBE30246:
	ldr	r0, [sp, #536]
	ldr	r4, [sp, #20]
	mov	r3, r10
	mov	r2, fp
	str	r0, [sp]
	vmov.f32	s3, s19
	vmov.f32	s2, s16
	vmov.f32	s1, s18
	vmov.f32	s0, s17
	mov	r0, r4
	bl	emitQuad
.LVL17170:
	mov	r2, #0
	add	r3, r4, #28672
	str	r2, [r3, #544]
	b	.L16724
.LVL17171:
.L16755:
.LBE30261:
.LBB30262:
.LBB30242:
.LBB30241:
	add	r3, sp, #160
	add	r2, sp, #128
	str	r3, [sp, #4]
	add	r3, sp, #144
	vmov.f32	s1, s30
	vmov.f32	s0, s18
	mov	r1, r8
	mov	r0, r10
	str	r2, [sp, #36]
	str	r3, [sp, #40]
	str	r3, [sp]
	mov	r3, r2
	ldr	r2, [sp, #536]
	bl	quadPoint
.LVL17172:
	add	r3, sp, #164
	str	r3, [sp, #4]
	add	r3, sp, #148
	vmov.f32	s0, s17
	mov	r1, r8
	mov	r0, r10
	ldr	r2, [sp, #536]
	str	r3, [sp]
	add	r3, sp, #132
	bl	quadPoint
.LVL17173:
	add	r3, sp, #168
	str	r3, [sp, #4]
	add	r3, sp, #152
	vmov.f32	s0, s17
	mov	r1, r8
	mov	r0, r10
	ldr	r2, [sp, #536]
	str	r3, [sp]
	vmov.f32	s1, s31
	add	r3, sp, #136
	bl	quadPoint
.LVL17174:
	add	r3, sp, #172
	str	r3, [sp, #4]
	add	r3, sp, #156
	str	r3, [sp]
	vmov.f32	s0, s18
	mov	r1, r8
	mov	r0, r10
	ldr	r2, [sp, #536]
	add	r3, sp, #140
	bl	quadPoint
.LVL17175:
	b	.L16756
.L16759:
.LBB30225:
.LBB30226:
	ldr	r3, [sp, #20]
.LBE30226:
.LBE30225:
	ldr	r2, [fp, #20]
.LBB30234:
.LBB30231:
	add	r3, r3, #24576
	ldrb	r3, [r3, #1464]	@ zero_extendqisi2
	cmp	r3, #0
.LBE30231:
.LBE30234:
	ldr	r3, [sp, #24]
.LBB30235:
.LBB30141:
	vmoveq.f32	s3, s22
	vmoveq.f32	s1, s23
.LBE30141:
.LBE30235:
	mla	r2, r2, r3, r5
.LVL17176:
.LBB30236:
.LBI30225:
.LBB30232:
	bne	.L16816
.LVL17177:
.L16761:
.LBB30227:
.LBI30227:
.LBB30228:
	rsb	r2, r2, r2, lsl #4
.LVL17178:
	add	r7, r7, r2, lsl #2
.LVL17179:
.LBB30229:
.LBI30229:
.LBB30230:
	ldr	r1, [r7, #52]
	cmp	r1, #0
	moveq	r1, r7
	b	.L16760
.LVL17180:
.L16810:
.LBE30230:
.LBE30229:
.LBE30228:
.LBE30227:
.LBE30232:
.LBE30236:
	ldr	r3, .L16818+8
	ldrb	r3, [r3]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L16758
	b	.L16757
.LVL17181:
.L16816:
.LBB30237:
.LBB30233:
	add	r3, sp, #112
.LVL17182:
	str	r3, [sp]
	add	r3, sp, #124
.LVL17183:
	str	r3, [sp, #12]
	add	r3, sp, #120
.LVL17184:
	str	r3, [sp, #8]
	add	r3, sp, #116
.LVL17185:
	mov	r1, fp
	str	r3, [sp, #4]
	ldr	r0, [sp, #20]
	mov	r3, r4
.LVL17186:
	vstr.32	s15, [sp, #112]
	vstr.32	s2, [sp, #120]
	str	r2, [sp, #28]
	vstr.32	s23, [sp, #116]
	vstr.32	s22, [sp, #124]
	bl	palTileTexSlow
.LVL17187:
	cmp	r4, r0
	vldr.32	s15, [sp, #112]
.LVL17188:
	mov	r1, r0
	vldr.32	s1, [sp, #116]
.LVL17189:
	vldr.32	s2, [sp, #120]
.LVL17190:
	vldr.32	s3, [sp, #124]
.LVL17191:
	ldr	r2, [sp, #28]
	ldreq	r7, [fp, #28]
	bne	.L16760
	b	.L16761
.LVL17192:
.L16808:
.LBE30233:
.LBE30237:
.LBE30241:
.LBE30242:
.LBE30262:
.LBB30263:
	mov	r2, r1
	str	lr, [sp, #48]
	mla	r1, lr, r3, r6
	str	fp, [sp, #80]
	vmul.f32	s13, s18, s17
	vmul.f32	s23, s27, s20
.LBE30263:
	mov	r6, r2
.LVL17193:
	mov	r7, r2
	vmov.f32	s30, s18
	mov	lr, r3
	vstr.32	s17, [sp, #60]
	mov	fp, r5
.LVL17194:
	str	r3, [sp, #56]
	str	r4, [sp, #72]
	str	ip, [sp, #52]
	str	r9, [sp, #76]
	str	r10, [sp, #84]
.LVL17195:
.L16742:
.LBB30278:
.LBB30264:
.LBB30265:
.LBB30266:
.LBB30267:
.LBB30268:
	vmov	s15, lr	@ int
	vcvt.f32.s32	s15, s15
	vmul.f32	s15, s15, s28
	vadd.f32	s14, s15, s28
	vcmpe.f32	s9, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s29
	vsub.f32	s12, s16, s15
	vmovgt.f32	s15, s9
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s14, s29
	vsub.f32	s11, s15, s16
	vcmpe.f32	s15, s14
	vmov.f32	s22, s12
	vsub.f32	s14, s14, s16
	vmrs	APSR_nzcv, FPSCR
	vmla.f32	s22, s11, s13
	vmla.f32	s12, s14, s13
	movge	r9, #1
	vmov.f32	s17, s23
	mov	r4, r2
	vmov.f32	s23, s16
	vmul.f32	s22, s22, s10
	vmov.f32	s16, s19
.LVL17196:
	vmul.f32	s18, s12, s10
	movlt	r9, #0
	vmov.f32	s31, s9
	vstr.32	s10, [sp, #44]
	vmov.f32	s19, s13
.LBE30268:
.LBE30267:
.LBE30266:
	ldr	r5, [sp, #64]
.LBB30277:
	sub	r10, r1, r2
	str	r2, [sp, #28]
	str	r1, [sp, #36]
	str	lr, [sp, #40]
.LVL17197:
.L16746:
.LBB30273:
.LBI30267:
.LBB30269:
	vmov	s15, r5	@ int
	vcvt.f32.s32	s2, s15
	vmul.f32	s2, s2, s21
.LVL17198:
	vadd.f32	s15, s2, s21
.LVL17199:
	vcmpe.f32	s24, s2
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s26
	vmovle.f32	s14, s2
	vmovgt.f32	s14, s24
.LVL17200:
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s15, s26
.LVL17201:
	vcmpe.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, r9
	orrge	r3, r9, #1
	cmp	r3, #0
.LBE30269:
.LBE30273:
	add	r2, r10, r4
.LBB30274:
.LBB30270:
	bne	.L16744
.LBE30270:
.LBE30274:
	ldrd	r0, [sp, #20]
	vsub.f32	s2, s25, s2
.LVL17202:
.LBB30275:
.LBB30271:
.LBE30271:
.LBE30275:
.LBB30276:
.LBB30272:
	vsub.f32	s15, s15, s25
.LVL17203:
	vsub.f32	s14, s14, s25
.LVL17204:
	vmov.f32	s4, s2
	vmla.f32	s2, s14, s17
.LVL17205:
	vmla.f32	s4, s15, s17
.LVL17206:
.LBE30272:
.LBE30276:
	mov	r3, r8
	str	r2, [sp]
	vmov.f32	s5, s18
	add	r2, sp, #104
	vmov.f32	s3, s22
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	vmul.f32	s4, s4, s16
	vmul.f32	s2, s2, s16
	bl	palReadyCopy
.LVL17207:
	mov	r2, #1
	cmp	r0, #0
	add	r3, sp, #176
	str	r0, [r3, r4, lsl #2]
	sub	r3, r4, #32
	lsl	r3, r2, r3
	rsb	r1, r4, #32
	orr	r3, r3, r2, lsr r1
	orr	r2, r6, r2, lsl r4
	movne	r6, r2
.LVL17208:
	orrne	r7, r3, r7
.LVL17209:
.L16744:
.LBE30277:
	add	r5, r5, #1
.LVL17210:
	cmp	fp, r5
	add	r4, r4, #1
.LVL17211:
	bge	.L16746
.LBE30265:
	ldr	lr, [sp, #40]
	ldr	r3, [sp, #68]
	add	lr, lr, #1
	ldr	r2, [sp, #28]
	cmp	r3, lr
	ldr	r3, [sp, #52]
	ldr	r1, [sp, #36]
	add	r2, r2, r3
.LVL17212:
	ldr	r3, [sp, #48]
	vmov.f32	s13, s19
	vmov.f32	s9, s31
	vmov.f32	s19, s16
	vldr.32	s10, [sp, #44]
	vmov.f32	s16, s23
	add	r1, r1, r3
	vmov.f32	s23, s17
.LVL17213:
	bge	.L16742
.LVL17214:
	add	r4, sp, #72
	ldr	r3, [sp, #56]
	vmov.f32	s18, s30
	ldm	r4, {r4, r9, fp}
.LVL17215:
	vldr.32	s17, [sp, #60]
	strd	r6, [sp, #52]
.LVL17216:
	ldr	r10, [sp, #84]
	b	.L16747
.LVL17217:
.L16764:
.LBE30264:
.LBE30278:
.LBB30279:
.LBB30125:
	str	r2, [sp, #24]
	b	.L16728
.LVL17218:
.L16813:
	mov	r3, #0
	str	r3, [sp, #24]
.LBE30125:
.LBE30279:
	ldr	r3, [sp, #20]
	ldr	r3, [r3, #736]
.LVL17219:
	sub	r8, r9, r3
	ldr	r3, .L16818+12
	asr	r8, r8, #2
	mul	r8, r3, r8
	b	.L16817
.LVL17220:
.L16809:
	ldr	r1, [sp, #536]
	ldrb	r0, [r1, #1]	@ zero_extendqisi2
	ldrb	r1, [r1, #5]	@ zero_extendqisi2
	cmp	r1, r0
	bne	.L16748
	ldr	r0, [sp, #536]
	ldr	ip, [sp, #536]
	ldrb	r0, [r0, #2]	@ zero_extendqisi2
	ldrb	ip, [ip, #6]	@ zero_extendqisi2
	cmp	ip, r0
	bne	.L16748
	ldr	ip, [sp, #536]
	ldrb	lr, [ip, #3]	@ zero_extendqisi2
	ldrb	ip, [ip, #7]	@ zero_extendqisi2
	cmp	ip, lr
	bne	.L16748
	ldr	ip, [sp, #536]
	ldrb	ip, [ip, #8]	@ zero_extendqisi2
	cmp	ip, r2
	bne	.L16748
	ldr	r2, [sp, #536]
	ldrb	r5, [r2, #9]	@ zero_extendqisi2
	cmp	r5, r1
	bne	.L16748
	ldrb	r2, [r2, #10]	@ zero_extendqisi2
	cmp	r2, r0
	bne	.L16748
	ldr	r2, [sp, #536]
	ldrb	r2, [r2, #11]	@ zero_extendqisi2
	cmp	r2, lr
	bne	.L16748
	ldr	r2, [sp, #536]
	ldrb	r2, [r2, #12]	@ zero_extendqisi2
	cmp	r2, ip
	bne	.L16748
	ldr	r2, [sp, #536]
	ldrb	r2, [r2, #13]	@ zero_extendqisi2
	cmp	r2, r5
	bne	.L16748
	ldr	r2, [sp, #536]
	ldrb	r2, [r2, #14]	@ zero_extendqisi2
	cmp	r2, r0
	bne	.L16748
	ldr	r2, [sp, #536]
	ldrb	ip, [r2, #15]	@ zero_extendqisi2
	sub	ip, ip, lr
	clz	ip, ip
	lsr	ip, ip, #5
	b	.L16750
.LVL17221:
.L16807:
	ldr	r2, [sp, #32]
	ldr	r1, [sp, #64]
	sub	r4, r2, r1
	b	.L16741
.LVL17222:
.L16814:
.LBB30280:
	mov	r1, r9
	mov	r8, #1
.LVL17223:
	mov	r9, #0
.LVL17224:
	mov	r0, r4
.LVL17225:
	mov	r3, r5
	mov	r2, r5
	strd	r8, [sp, #8]
	str	r5, [sp, #4]
	str	r5, [sp]
	bl	CtrTextures_ensureTilesBut
.LVL17226:
	add	r0, sp, #176
	str	r0, [sp, #12]
	add	r0, sp, #160
	str	r0, [sp, #8]
	add	r0, sp, #144
	str	r0, [sp, #4]
	add	r0, sp, #128
	add	r1, sp, #104
	str	r0, [sp]
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	mov	r3, r5
	mov	r2, r6
	ldr	r0, [sp, #20]
	bl	palDrawFrom
.LVL17227:
	vldr.32	s17, [sp, #128]
	mov	r1, r0
.LVL17228:
	vldr.32	s18, [sp, #144]
	vldr.32	s16, [sp, #160]
	vldr.32	s19, [sp, #176]
	b	.L16735
.LVL17229:
.L16815:
.LBB30255:
.LBB30252:
	add	r3, sp, #176
.LVL17230:
	str	r3, [sp, #12]
	add	r3, sp, #160
.LVL17231:
	str	r3, [sp, #8]
	add	r3, sp, #144
.LVL17232:
	str	r3, [sp, #4]
	add	r3, sp, #128
.LVL17233:
	mov	r1, r9
	str	r3, [sp]
	mov	r2, r4
	mov	r3, r5
.LVL17234:
	ldr	r0, [sp, #20]
	bl	palTileTexSlow
.LVL17235:
	cmp	r5, r0
.LBE30252:
.LBE30255:
	vldr.32	s17, [sp, #128]
.LBB30256:
.LBB30253:
	mov	r1, r0
.LVL17236:
.LBE30253:
.LBE30256:
	vldr.32	s18, [sp, #144]
	vldr.32	s16, [sp, #160]
	vldr.32	s19, [sp, #176]
.LBB30257:
.LBB30254:
	bne	.L16735
	ldr	r5, [r9, #28]
.LVL17237:
	b	.L16737
.LBE30254:
.LBE30257:
.LBE30280:
.LFE558:
	.size	emitPageTiles, .-emitPageTiles
@@ n3ds helper
emitPageTiles:
.LVL17013:
.LFB558:
	@ args = 4, pretend = 0, frame = 408
	@ frame_needed = 0, uses_anonymous_args = 0
	vldr.32	s15, [r1, #12]	@ int
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11, d12, d13, d14, d15}
	vcvt.f32.s32	s21, s15
	vldr.32	s15, [r1, #16]	@ int
	mov	r10, r3
	ldr	r3, [r0, #736]
.LVL17014:
	mov	fp, r0
	cmp	r3, r1
	mov	r9, r1
	vmov.f32	s25, s0
	vmov.f32	s16, s1
	vmov.f32	s24, s2
	vmov.f32	s29, s3
	mov	r8, r2
	vcvt.f32.s32	s28, s15
	sub	sp, sp, #428
	bhi	.L16933
	ldr	r2, [r0, #740]
.LVL17015:
	add	r2, r2, r2, lsl #2
	add	r2, r2, r2, lsl #2
	add	r2, r3, r2, lsl #2
	cmp	r1, r2
	bcc	.L16934
.L16933:
	mov	r2, #0
	mvn	r3, #0
	ldr	lr, [r9, #20]
	strd	r2, [sp, #20]
.LVL17016:
	cmp	lr, #1
	beq	.L17013
.LVL17017:
.L16941:
	vsub.f32	s27, s24, s25
.LVL17018:
	vsub.f32	s18, s29, s16
.LVL17019:
	vcmp.f32	s27, #0
	vmrs	APSR_nzcv, FPSCR
	vcmp.f32	s18, #0
	moveq	r3, #1
	movne	r3, #0
	vmrs	APSR_nzcv, FPSCR
	orreq	r3, r3, #1
	cmp	r3, #0
	bne	.L16932
	vcmpe.f32	s24, s25
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s29, s16
	vmovle.f32	s26, s25
	vmovgt.f32	s26, s24
	vldr.32	s15, .L17024
	vmovgt.f32	s24, s25
.LVL17020:
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s13, s26, s15
	vmovle.f32	s9, s29
	vmovgt.f32	s9, s16
.LVL17021:
	vdiv.f32	s14, s24, s21
	vmovle.f32	s29, s16
.LVL17022:
	vdiv.f32	s12, s13, s21
	vsub.f32	s15, s29, s15
	vcvt.s32.f32	s14, s14
	vdiv.f32	s13, s9, s28
	vstr.32	s14, [sp, #60]	@ int
	vdiv.f32	s14, s15, s28
	vcvt.s32.f32	s15, s12
	vstr.32	s15, [sp, #28]	@ int
.LVL17023:
	vcvt.s32.f32	s15, s13
.LVL17024:
	ldr	r3, [sp, #60]
	ldr	r2, [sp, #28]
	bic	r3, r3, r3, asr #31
	str	r3, [sp, #60]
	vmov	r3, s15	@ int
	vcvt.s32.f32	s15, s14
	cmp	lr, r2
	vstr.32	s15, [sp, #64]	@ int
.LVL17025:
	suble	r2, lr, #1
	ldr	r1, [sp, #64]
	strle	r2, [sp, #28]
.LVL17026:
	ldr	r2, [r9, #24]
	bic	r3, r3, r3, asr #31
.LVL17027:
	cmp	r2, r1
	suble	r2, r2, #1
	strle	r2, [sp, #64]
	ldr	r1, [sp, #28]
	ldr	r2, [sp, #60]
	ldr	r0, [sp, #64]
	cmp	r3, r0
	cmple	r2, r1
	movgt	r1, #1
	movle	r1, #0
	bgt	.L16932
.LVL17028:
	vldr.32	s15, .L17024+4
.LVL17029:
	ldr	r2, [sp, #20]
	vdiv.f32	s10, s15, s28
	cmp	r2, #0
	vdiv.f32	s19, s15, s21
	vdiv.f32	s20, s15, s27
	vdiv.f32	s17, s15, s18
	beq	.L17014
	ldr	r5, [sp, #28]
	ldr	r6, [sp, #60]
	ldr	r2, [sp, #64]
	sub	r4, r5, r6
	sub	r2, r2, r3
	add	r2, r2, #1
	add	ip, r4, #1
	mul	r2, r2, ip
	cmp	r2, #64
	ble	.L17015
.L16949:
	mov	r2, #0
	str	r2, [sp, #48]
	str	r2, [sp, #52]
.LVL17030:
.L16955:
	ldr	r2, [sp, #48]
	mov	r1, r9
	str	r2, [sp, #8]
	ldr	r2, [sp, #52]
	add	r0, fp, #728
	str	r2, [sp, #12]
	ldr	r2, [sp, #64]
	vstr.32	s10, [sp, #32]	@ int
	str	r2, [sp, #4]
	ldr	r2, [sp, #28]
	vstr.32	s9, [sp, #24]	@ int
.LVL17031:
	str	r2, [sp]
	ldr	r2, [sp, #60]
	str	r3, [sp, #20]
	bl	CtrTextures_ensureTilesBut
.LVL17032:
	ldr	r3, [sp, #528]
	vldr.32	s9, [sp, #24]	@ int
	ldrb	r1, [r3]	@ zero_extendqisi2
	ldrb	r2, [r3, #4]	@ zero_extendqisi2
	vldr.32	s10, [sp, #32]	@ int
	cmp	r2, r1
	ldr	r3, [sp, #20]
	beq	.L17016
.L16956:
	mov	ip, #0
.L16958:
.LVL17033:
.LBB29782:
	mov	r2, r10
	add	r4, r4, #1
	mov	r10, r8
	str	r4, [sp, #92]
	mov	r8, fp
	mov	r4, #0
	mov	fp, r2
.LVL17034:
	str	ip, [sp, #56]
.LVL17035:
.L16959:
.LBB29783:
.LBB29784:
.LBB29785:
.LBB29786:
	vmov	s15, r3	@ int
	vcvt.f32.s32	s15, s15
	vmul.f32	s15, s15, s28
	vadd.f32	s14, s15, s28
	vcmpe.f32	s9, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s29
	vsub.f32	s22, s16, s15
	vmovgt.f32	s15, s9
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s14, s29
	vsub.f32	s12, s15, s16
	vsub.f32	s13, s14, s16
	vcmpe.f32	s15, s14
	vmov.f32	s23, s22
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s30, s12, s17
	vmul.f32	s31, s13, s17
.LBE29786:
.LBE29785:
	add	r2, r8, #28672
	str	r2, [sp, #40]
.LBB29796:
.LBB29787:
	vmla.f32	s23, s18, s30
	movge	r2, #1
	vmla.f32	s22, s18, s31
	movlt	r2, #0
	vstr.32	s29, [sp, #68]
	mov	r6, r4
	vmul.f32	s23, s23, s10
	vmul.f32	s22, s22, s10
	vstr.32	s9, [sp, #72]
	vstr.32	s18, [sp, #80]
	vstr.32	s10, [sp, #84]
	vstr.32	s17, [sp, #88]
	vmov.f32	s29, s16
.LBE29787:
.LBE29796:
.LBE29784:
	ldr	r5, [sp, #60]
.LBB29891:
.LBB29797:
.LBB29788:
	str	r2, [sp, #44]
	str	r4, [sp, #76]
	str	r3, [sp, #20]
	b	.L16970
.L17025:
	.align	2
.L17024:
	.word	981668463
	.word	1065353216
	.word	ctrTileInside
	.word	-1030792151
	.word	ctrTcSetIn
.LVL17036:
.L17019:
.LBE29788:
.LBE29797:
	ldr	r3, [sp, #48]
	ldr	r1, [sp, #52]
	rsb	r2, r6, #32
	lsr	r3, r3, r6
	orr	r3, r3, r1, lsl r2
	sub	r2, r6, #32
	orr	r3, r3, r1, lsr r2
	tst	r3, #1
	beq	.L16960
	mov	r3, #1
	str	r3, [sp, #24]
.L16961:
.LVL17037:
.LBB29798:
.LBI29785:
.LBB29789:
	vmov	s15, r5	@ int
	vcvt.f32.s32	s2, s15
	vmul.f32	s16, s2, s21
.LVL17038:
	vadd.f32	s17, s16, s21
.LVL17039:
	vcmpe.f32	s24, s16
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s26
	vmovle.f32	s18, s16
	vmovgt.f32	s18, s24
.LVL17040:
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s17, s26
.LVL17041:
	vcmpe.f32	s18, s17
	vmrs	APSR_nzcv, FPSCR
	ldr	r3, [sp, #44]
	orrge	r3, r3, #1
	cmp	r3, #0
	bne	.L16962
	vsub.f32	s15, s18, s25
	vsub.f32	s17, s17, s25
.LVL17042:
.LBE29789:
.LBE29798:
	ldr	r3, [sp, #56]
.LBB29799:
.LBB29790:
	vmul.f32	s18, s15, s20
.LVL17043:
.LBE29790:
.LBE29799:
	cmp	r3, #0
.LBB29800:
.LBB29791:
	vmul.f32	s17, s17, s20
.LVL17044:
.LBE29791:
.LBE29800:
	beq	.L16963
.LVL17045:
.LBB29801:
.LBI29801:
.LBB29802:
	vldr.32	s15, [r10]
	vldr.32	s10, [r10, #4]
	vldr.32	s14, [fp]
	vsub.f32	s10, s10, s15
	vmov.f32	s8, s15
	vldr.32	s5, [fp, #4]
	vmla.f32	s8, s18, s10
.LVL17046:
.LBE29802:
.LBE29801:
.LBB29814:
.LBB29815:
	vmla.f32	s15, s17, s10
.LBE29815:
.LBE29814:
.LBB29828:
.LBB29803:
	vldr.32	s9, [r10, #12]
	vsub.f32	s5, s5, s14
.LBE29803:
.LBE29828:
.LBB29829:
.LBB29816:
	vmov.f32	s10, s14
.LBE29816:
.LBE29829:
.LBB29830:
.LBB29804:
	vldr.32	s6, [r10, #8]
.LBE29804:
.LBE29830:
.LBB29831:
.LBB29817:
	vmla.f32	s10, s17, s5
.LBE29817:
.LBE29831:
.LBB29832:
.LBB29805:
	vmla.f32	s14, s18, s5
.LVL17047:
	vldr.32	s11, [fp, #12]
	vsub.f32	s6, s6, s9
.LVL17048:
	vmov.f32	s5, s9
	vldr.32	s7, [fp, #8]
	vmla.f32	s5, s18, s6
.LVL17049:
	vsub.f32	s7, s7, s11
.LVL17050:
.LBE29805:
.LBE29832:
.LBB29833:
.LBB29818:
	vmla.f32	s9, s17, s6
.LBE29818:
.LBE29833:
.LBB29834:
.LBB29806:
	vmov.f32	s6, s11
.LBE29806:
.LBE29834:
.LBB29835:
.LBB29819:
	vmla.f32	s11, s17, s7
.LVL17051:
.LBE29819:
.LBE29835:
.LBB29836:
.LBB29807:
	vmla.f32	s6, s18, s7
.LVL17052:
.LBE29807:
.LBE29836:
.LBB29837:
.LBB29820:
	vsub.f32	s11, s11, s10
.LBE29820:
.LBE29837:
.LBB29838:
.LBB29808:
	vsub.f32	s7, s6, s14
.LBE29808:
.LBE29838:
.LBB29839:
.LBB29821:
	vmov.f32	s6, s10
.LVL17053:
.LBE29821:
.LBE29839:
.LBB29840:
.LBB29809:
	vsub.f32	s5, s5, s8
.LVL17054:
.LBE29809:
.LBE29840:
.LBB29841:
.LBB29822:
	vmla.f32	s6, s30, s11
.LBE29822:
.LBE29841:
.LBB29842:
.LBB29843:
	vmla.f32	s10, s31, s11
.LBE29843:
.LBE29842:
.LBB29849:
.LBB29850:
	vmov.f32	s11, s8
.LBE29850:
.LBE29849:
.LBB29855:
.LBB29810:
	vmla.f32	s8, s30, s5
.LVL17055:
.LBE29810:
.LBE29855:
.LBB29856:
.LBB29851:
	vmla.f32	s11, s31, s5
.LVL17056:
.LBE29851:
.LBE29856:
.LBB29857:
.LBB29811:
	vmov.f32	s5, s14
.LBE29811:
.LBE29857:
.LBB29858:
.LBB29823:
	vsub.f32	s9, s9, s15
.LBE29823:
.LBE29858:
.LBB29859:
.LBB29812:
	vmla.f32	s5, s30, s7
.LBE29812:
.LBE29859:
.LBB29860:
.LBB29852:
	vmla.f32	s14, s31, s7
.LVL17057:
.LBE29852:
.LBE29860:
.LBB29861:
.LBB29844:
	vmov.f32	s7, s15
.LBE29844:
.LBE29861:
.LBB29862:
.LBB29824:
	vmla.f32	s15, s30, s9
.LBE29824:
.LBE29862:
.LBB29863:
.LBB29845:
	vmla.f32	s7, s31, s9
.LBE29845:
.LBE29863:
.LBB29864:
.LBB29825:
	vstr.32	s6, [sp, #140]
.LBE29825:
.LBE29864:
.LBB29865:
.LBB29813:
	vstr.32	s8, [sp, #120]
	vstr.32	s5, [sp, #136]
.LVL17058:
.LBE29813:
.LBE29865:
.LBB29866:
.LBI29814:
.LBB29826:
.LBE29826:
.LBE29866:
.LBB29867:
.LBB29846:
	vstr.32	s10, [sp, #144]
.LBE29846:
.LBE29867:
.LBB29868:
.LBB29853:
	vstr.32	s11, [sp, #132]
	vstr.32	s14, [sp, #148]
.LBE29853:
.LBE29868:
.LBB29869:
.LBB29847:
	vstr.32	s7, [sp, #128]
.LBE29847:
.LBE29869:
.LBB29870:
.LBB29827:
	vstr.32	s15, [sp, #124]
.LVL17059:
.LBE29827:
.LBE29870:
.LBB29871:
.LBI29842:
.LBB29848:
.LBE29848:
.LBE29871:
.LBB29872:
.LBI29849:
.LBB29854:
.LBE29854:
.LBE29872:
	ldr	r3, [sp, #528]
	ldr	r0, [r3]	@ unaligned
	add	r3, sp, #136
	str	r3, [sp, #36]
	add	r3, sp, #120
	str	r0, [sp, #164]
	str	r3, [sp, #32]
	str	r0, [sp, #160]
	str	r0, [sp, #156]
	str	r0, [sp, #152]
.L16964:
	ldr	r3, [sp, #40]
	ldr	r2, [r3, #988]
	add	r3, r8, #20736
	add	r3, r3, #220
	cmp	r2, r3
	beq	.L17017
.L16965:
	ldr	r3, .L17024+8
	ldrb	r3, [r3]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L16966
.LVL17060:
.LBB29873:
.LBI29873:
.LBB29874:
	add	r3, r8, #12288
	ldrb	r3, [r3, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L16966
	mov	r0, r8
	ldr	r2, [sp, #36]
	ldr	r1, [sp, #32]
	bl	quadOutsideView.part.0
.LVL17061:
.LBE29874:
.LBE29873:
	cmp	r0, #0
	bne	.L16962
.L16966:
	vsub.f32	s2, s25, s16
.LBB29875:
.LBB29792:
	vmov.f32	s15, s2
	vmla.f32	s2, s27, s17
	vmla.f32	s15, s27, s18
.LBE29792:
.LBE29875:
	ldr	r3, [sp, #24]
.LBB29876:
.LBB29793:
	vmul.f32	s15, s15, s19
.LBE29793:
.LBE29876:
	cmp	r3, #0
.LBB29877:
.LBB29794:
	vmul.f32	s2, s2, s19
.LBE29794:
.LBE29877:
	beq	.L16967
	add	r3, sp, #168
	ldr	r2, [r3, r6, lsl #2]
	add	r3, sp, #104
	str	r3, [sp]
	add	r3, sp, #116
	str	r3, [sp, #12]
	add	r3, sp, #112
	str	r3, [sp, #8]
	add	r3, sp, #108
	vmov.f32	s1, s28
	str	r3, [sp, #4]
	add	r1, sp, #96
	vmov.f32	s0, s21
	mov	r3, #0
	mov	r0, r8
	vstr.32	s15, [sp, #104]
	vstr.32	s2, [sp, #112]
	vstr.32	s23, [sp, #108]
	vstr.32	s22, [sp, #116]
	bl	palDrawFrom
.LVL17062:
	vldr.32	s15, [sp, #104]
.LVL17063:
	mov	r1, r0
	vldr.32	s1, [sp, #108]
.LVL17064:
	vldr.32	s2, [sp, #112]
.LVL17065:
	vldr.32	s3, [sp, #116]
.LVL17066:
.L16968:
	ldrd	r2, [sp, #32]
	add	r0, sp, #152
	str	r0, [sp]
	vmov.f32	s0, s15
	mov	r0, r8
	bl	emitQuad
.LVL17067:
	mov	r3, #0
	ldr	r2, [sp, #40]
	str	r3, [r2, #544]
.LVL17068:
.L16962:
.LBE29891:
	ldr	r3, [sp, #28]
	add	r5, r5, #1
.LVL17069:
	cmp	r3, r5
	add	r6, r6, #1
.LVL17070:
	blt	.L17018
.LVL17071:
.L16970:
.LBB29892:
	ldr	r4, [r9, #20]
	ldr	r3, [sp, #20]
	ldr	r7, [r9, #28]
	mla	r4, r4, r3, r5
	cmp	r6, #63
	rsb	r4, r4, r4, lsl #4
	add	r4, r7, r4, lsl #2
.LVL17072:
	bls	.L17019
.L16960:
.LVL17073:
	ldrb	r3, [r4, #41]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L16962
	mov	r3, #0
	str	r3, [sp, #24]
	b	.L16961
.LVL17074:
.L17018:
.LBE29892:
.LBE29783:
	ldr	r3, [sp, #20]
	ldr	r2, [sp, #64]
	add	r3, r3, #1
	ldr	r4, [sp, #76]
.LVL17075:
	cmp	r2, r3
	ldr	r2, [sp, #92]
	vmov.f32	s16, s29
	vldr.32	s9, [sp, #72]
	vldr.32	s18, [sp, #80]
	vldr.32	s10, [sp, #84]
	vldr.32	s17, [sp, #88]
	vldr.32	s29, [sp, #68]
.LVL17076:
	add	r4, r4, r2
.LVL17077:
	bge	.L16959
.LVL17078:
.L16932:
.LBE29782:
	add	sp, sp, #428
	@ sp needed
	vldm	sp!, {d8-d15}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL17079:
.L16934:
.LBB29895:
.LBI29895:
.LBB29896:
	add	r2, r0, #24576
	ldrb	r2, [r2, #1464]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16972
	add	r2, r0, #28672
	ldrb	r2, [r2, #480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16972
	add	r0, r0, #728
.LVL17080:
	bl	CtrTextures_roomThrashing
.LVL17081:
	subs	r4, r0, #0
	bne	.L17020
	mov	r0, fp
	add	r1, sp, #96
.LVL17082:
	bl	palPlanFor
.LVL17083:
	subs	r3, r0, #0
	str	r3, [sp, #20]
.LBE29896:
.LBE29895:
	ldr	r3, [fp, #736]
.LBB29900:
.LBB29897:
	beq	.L16936
	ldrb	r2, [sp, #100]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16939
	ldrb	r2, [sp, #102]	@ zero_extendqisi2
	cmp	r2, #0
	strne	r4, [sp, #20]
	bne	.L16936
.L16939:
	ldrb	r2, [sp, #101]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16936
	ldrb	r2, [sp, #103]	@ zero_extendqisi2
	cmp	r2, #0
	ldr	r2, [sp, #20]
	movne	r2, #0
	str	r2, [sp, #20]
.LVL17084:
.L16936:
.LBE29897:
.LBE29900:
	sub	r3, r9, r3
	asr	r2, r3, #2
	ldr	r3, .L17024+12
	ldr	lr, [r9, #20]
	mul	r3, r3, r2
	cmp	lr, #1
	str	r3, [sp, #24]
.LVL17085:
	bne	.L16941
.L17013:
	ldr	r3, [r9, #24]
.LVL17086:
	cmp	r3, #1
	bne	.L16941
.LBB29901:
	vdiv.f32	s18, s16, s28
	vdiv.f32	s17, s25, s21
	vdiv.f32	s16, s24, s21
.LVL17087:
	vdiv.f32	s19, s29, s28
	ldr	r1, [sp, #20]
	vstr.32	s17, [sp, #120]
	cmp	r1, #0
	vstr.32	s18, [sp, #136]
	vstr.32	s16, [sp, #152]
	vstr.32	s19, [sp, #168]
.LBE29901:
.LBB29914:
.LBB29898:
	add	r4, fp, #728
.LBE29898:
.LBE29914:
.LBB29915:
	beq	.L16942
	mov	r5, #0
	vmov.f32	s5, s19
	vmov.f32	s4, s16
	vmov.f32	s3, s18
	vmov.f32	s2, s17
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	mov	r0, fp
	ldr	r3, [sp, #24]
	add	r2, sp, #96
	str	r5, [sp]
	bl	palReadyCopy
.LVL17088:
	subs	r6, r0, #0
	bne	.L17021
.LVL17089:
.L16942:
	mov	r0, r4
	mov	r4, #0
	mov	r1, r9
	mov	r3, r4
	mov	r2, r4
	str	r4, [sp, #4]
	str	r4, [sp]
	bl	CtrTextures_ensureTiles
.LVL17090:
	ldr	r5, [r9, #28]
	ldrb	r3, [r5, #41]	@ zero_extendqisi2
	cmp	r3, r4
	beq	.L16932
.LVL17091:
.LBB29902:
.LBI29902:
.LBB29903:
	add	r3, fp, #24576
	ldrb	r3, [r3, #1464]	@ zero_extendqisi2
	cmp	r3, r4
	bne	.L17022
.LVL17092:
.L16945:
.LBB29904:
.LBI29904:
.LBB29905:
.LBB29906:
.LBI29906:
.LBB29907:
	ldr	r1, [r5, #52]
	cmp	r1, #0
	moveq	r1, r5
.LVL17093:
.L16943:
.LBE29907:
.LBE29906:
.LBE29905:
.LBE29904:
.LBE29903:
.LBE29902:
	ldr	r0, [sp, #528]
	mov	r3, r10
	mov	r2, r8
	str	r0, [sp]
	vmov.f32	s3, s19
	vmov.f32	s2, s16
	vmov.f32	s1, s18
	vmov.f32	s0, s17
	mov	r0, fp
	bl	emitQuad
.LVL17094:
	mov	r2, #0
	add	r3, fp, #28672
	str	r2, [r3, #544]
	b	.L16932
.LVL17095:
.L16963:
.LBE29915:
.LBB29916:
.LBB29894:
.LBB29893:
	add	r3, sp, #152
	add	r2, sp, #120
	str	r3, [sp, #4]
	add	r3, sp, #136
	vmov.f32	s1, s30
	vmov.f32	s0, s18
	mov	r1, fp
	mov	r0, r10
	str	r2, [sp, #32]
	str	r3, [sp, #36]
	str	r3, [sp]
	mov	r3, r2
	ldr	r2, [sp, #528]
	bl	quadPoint
.LVL17096:
	add	r3, sp, #156
	str	r3, [sp, #4]
	add	r3, sp, #140
	vmov.f32	s0, s17
	mov	r1, fp
	mov	r0, r10
	ldr	r2, [sp, #528]
	str	r3, [sp]
	add	r3, sp, #124
	bl	quadPoint
.LVL17097:
	add	r3, sp, #160
	str	r3, [sp, #4]
	add	r3, sp, #144
	vmov.f32	s0, s17
	mov	r1, fp
	mov	r0, r10
	ldr	r2, [sp, #528]
	str	r3, [sp]
	vmov.f32	s1, s31
	add	r3, sp, #128
	bl	quadPoint
.LVL17098:
	add	r3, sp, #164
	str	r3, [sp, #4]
	add	r3, sp, #148
	str	r3, [sp]
	vmov.f32	s0, s18
	mov	r1, fp
	mov	r0, r10
	ldr	r2, [sp, #528]
	add	r3, sp, #132
	bl	quadPoint
.LVL17099:
	b	.L16964
.L16967:
.LBB29878:
.LBB29879:
	add	r3, r8, #24576
	ldrb	r3, [r3, #1464]	@ zero_extendqisi2
.LBE29879:
.LBE29878:
	ldr	r2, [sp, #20]
.LBB29887:
.LBB29884:
	cmp	r3, #0
.LBE29884:
.LBE29887:
	ldr	r3, [r9, #20]
.LBB29888:
.LBB29795:
	vmoveq.f32	s3, s22
	vmoveq.f32	s1, s23
.LBE29795:
.LBE29888:
	mla	r2, r3, r2, r5
.LVL17100:
.LBB29889:
.LBI29878:
.LBB29885:
	bne	.L17023
.LVL17101:
.L16969:
.LBB29880:
.LBI29880:
.LBB29881:
	rsb	r3, r2, r2, lsl #4
	add	r7, r7, r3, lsl #2
.LVL17102:
.LBB29882:
.LBI29882:
.LBB29883:
	ldr	r1, [r7, #52]
	cmp	r1, #0
	moveq	r1, r7
	b	.L16968
.LVL17103:
.L17017:
.LBE29883:
.LBE29882:
.LBE29881:
.LBE29880:
.LBE29885:
.LBE29889:
	ldr	r3, .L17024+16
	ldrb	r3, [r3]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L16966
	b	.L16965
.LVL17104:
.L17023:
.LBB29890:
.LBB29886:
	add	r3, sp, #104
.LVL17105:
	str	r3, [sp]
	add	r3, sp, #116
.LVL17106:
	str	r3, [sp, #12]
	add	r3, sp, #112
.LVL17107:
	str	r3, [sp, #8]
	add	r3, sp, #108
.LVL17108:
	mov	r1, r9
	str	r3, [sp, #4]
	mov	r0, r8
	mov	r3, r4
.LVL17109:
	vstr.32	s15, [sp, #104]
	vstr.32	s2, [sp, #112]
	str	r2, [sp, #24]
	vstr.32	s23, [sp, #108]
	vstr.32	s22, [sp, #116]
	bl	palTileTexSlow
.LVL17110:
	cmp	r4, r0
	vldr.32	s15, [sp, #104]
.LVL17111:
	mov	r1, r0
	vldr.32	s1, [sp, #108]
.LVL17112:
	vldr.32	s2, [sp, #112]
.LVL17113:
	vldr.32	s3, [sp, #116]
.LVL17114:
	ldr	r2, [sp, #24]
	ldreq	r7, [r9, #28]
	bne	.L16968
	b	.L16969
.LVL17115:
.L17015:
.LBE29886:
.LBE29890:
.LBE29893:
.LBE29894:
.LBE29916:
.LBB29917:
	mov	r2, r1
	str	lr, [sp, #48]
	mla	r1, lr, r3, r6
	str	r10, [sp, #84]
	vmul.f32	s13, s18, s17
	vmul.f32	s23, s27, s20
.LBE29917:
	mov	r6, r2
.LVL17116:
	mov	r7, r2
	vmov.f32	s30, s18
	mov	lr, r3
	vstr.32	s17, [sp, #68]
	mov	r10, r5
.LVL17117:
	str	r3, [sp, #56]
	str	r4, [sp, #72]
	str	ip, [sp, #52]
	str	r9, [sp, #76]
	str	r8, [sp, #80]
.LVL17118:
.L16950:
.LBB29930:
.LBB29918:
.LBB29919:
.LBB29920:
.LBB29921:
.LBB29922:
	vmov	s15, lr	@ int
	vcvt.f32.s32	s15, s15
	vmul.f32	s15, s15, s28
	vadd.f32	s14, s15, s28
	vcmpe.f32	s9, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s29
	vsub.f32	s12, s16, s15
	vmovgt.f32	s15, s9
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s14, s29
	vsub.f32	s11, s15, s16
	vcmpe.f32	s15, s14
	vmov.f32	s22, s12
	vsub.f32	s14, s14, s16
	vmrs	APSR_nzcv, FPSCR
	vmla.f32	s22, s11, s13
	vmla.f32	s12, s14, s13
	movge	r8, #1
	vmov.f32	s17, s23
	mov	r4, r2
	vmov.f32	s23, s16
	vmul.f32	s22, s22, s10
	vmov.f32	s16, s19
.LVL17119:
	vmul.f32	s18, s12, s10
	movlt	r8, #0
	vmov.f32	s31, s9
	vstr.32	s10, [sp, #44]
	vmov.f32	s19, s13
.LBE29922:
.LBE29921:
.LBE29920:
	ldr	r5, [sp, #60]
.LBB29929:
	sub	r9, r1, r2
	str	r2, [sp, #32]
	str	r1, [sp, #36]
	str	lr, [sp, #40]
.LVL17120:
.L16954:
.LBB29926:
.LBI29921:
.LBB29923:
	vmov	s15, r5	@ int
	vcvt.f32.s32	s2, s15
	vmul.f32	s2, s2, s21
.LVL17121:
	vadd.f32	s15, s2, s21
.LVL17122:
	vcmpe.f32	s24, s2
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s26
	vmovle.f32	s14, s2
	vmovgt.f32	s14, s24
.LVL17123:
	vmrs	APSR_nzcv, FPSCR
	vmovgt.f32	s15, s26
.LVL17124:
	vcmpe.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, r8
	orrge	r3, r8, #1
	cmp	r3, #0
.LBE29923:
.LBE29926:
	add	r2, r9, r4
.LBB29927:
.LBB29924:
	bne	.L16952
	vsub.f32	s2, s25, s2
.LVL17125:
.LBE29924:
.LBE29927:
.LBB29928:
.LBB29925:
	vsub.f32	s15, s15, s25
.LVL17126:
	vsub.f32	s14, s14, s25
.LVL17127:
	vmov.f32	s4, s2
	vmla.f32	s2, s14, s17
.LVL17128:
	vmla.f32	s4, s15, s17
.LVL17129:
.LBE29925:
.LBE29928:
	ldr	r3, [sp, #24]
	ldr	r1, [sp, #20]
	str	r2, [sp]
	vmov.f32	s5, s18
	add	r2, sp, #96
	vmov.f32	s3, s22
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	mov	r0, fp
	vmul.f32	s4, s4, s16
	vmul.f32	s2, s2, s16
	bl	palReadyCopy
.LVL17130:
	mov	r2, #1
	cmp	r0, #0
	add	r3, sp, #168
	str	r0, [r3, r4, lsl #2]
	sub	r3, r4, #32
	lsl	r3, r2, r3
	rsb	r1, r4, #32
	orr	r3, r3, r2, lsr r1
	orr	r2, r6, r2, lsl r4
	movne	r6, r2
.LVL17131:
	orrne	r7, r3, r7
.LVL17132:
.L16952:
.LBE29929:
	add	r5, r5, #1
.LVL17133:
	cmp	r10, r5
	add	r4, r4, #1
.LVL17134:
	bge	.L16954
.LBE29919:
	ldr	lr, [sp, #40]
	ldr	r3, [sp, #64]
	add	lr, lr, #1
	ldr	r2, [sp, #32]
	cmp	r3, lr
	ldr	r3, [sp, #52]
	ldr	r1, [sp, #36]
	add	r2, r2, r3
.LVL17135:
	ldr	r3, [sp, #48]
	vmov.f32	s13, s19
	vmov.f32	s9, s31
	vmov.f32	s19, s16
	vldr.32	s10, [sp, #44]
	vmov.f32	s16, s23
	add	r1, r1, r3
	vmov.f32	s23, s17
.LVL17136:
	bge	.L16950
.LVL17137:
	vmov.f32	s18, s30
	vldr.32	s17, [sp, #68]
	strd	r6, [sp, #48]
	ldr	r3, [sp, #56]
	ldr	r4, [sp, #72]
	ldr	r9, [sp, #76]
	ldr	r8, [sp, #80]
	ldr	r10, [sp, #84]
.LVL17138:
	b	.L16955
.LVL17139:
.L16972:
.LBE29918:
.LBE29930:
.LBB29931:
.LBB29899:
	str	r2, [sp, #20]
	b	.L16936
.LVL17140:
.L17020:
	mov	r3, #0
	str	r3, [sp, #20]
.LBE29899:
.LBE29931:
	ldr	r3, [fp, #736]
	b	.L16936
.LVL17141:
.L17016:
	ldr	r1, [sp, #528]
	ldrb	r0, [r1, #1]	@ zero_extendqisi2
	ldrb	r1, [r1, #5]	@ zero_extendqisi2
	cmp	r1, r0
	bne	.L16956
	ldr	r0, [sp, #528]
	ldr	ip, [sp, #528]
	ldrb	r0, [r0, #2]	@ zero_extendqisi2
	ldrb	ip, [ip, #6]	@ zero_extendqisi2
	cmp	ip, r0
	bne	.L16956
	ldr	ip, [sp, #528]
	ldrb	lr, [ip, #3]	@ zero_extendqisi2
	ldrb	ip, [ip, #7]	@ zero_extendqisi2
	cmp	ip, lr
	bne	.L16956
	ldr	ip, [sp, #528]
	ldrb	ip, [ip, #8]	@ zero_extendqisi2
	cmp	ip, r2
	bne	.L16956
	ldr	r2, [sp, #528]
	ldrb	r5, [r2, #9]	@ zero_extendqisi2
	cmp	r5, r1
	bne	.L16956
	ldrb	r2, [r2, #10]	@ zero_extendqisi2
	cmp	r2, r0
	bne	.L16956
	ldr	r2, [sp, #528]
	ldrb	r2, [r2, #11]	@ zero_extendqisi2
	cmp	r2, lr
	bne	.L16956
	ldr	r2, [sp, #528]
	ldrb	r2, [r2, #12]	@ zero_extendqisi2
	cmp	r2, ip
	bne	.L16956
	ldr	r2, [sp, #528]
	ldrb	r2, [r2, #13]	@ zero_extendqisi2
	cmp	r2, r5
	bne	.L16956
	ldr	r2, [sp, #528]
	ldrb	r2, [r2, #14]	@ zero_extendqisi2
	cmp	r2, r0
	bne	.L16956
	ldr	r2, [sp, #528]
	ldrb	ip, [r2, #15]	@ zero_extendqisi2
	sub	ip, ip, lr
	clz	ip, ip
	lsr	ip, ip, #5
	b	.L16958
.LVL17142:
.L17014:
	ldr	r2, [sp, #28]
	ldr	r1, [sp, #60]
	sub	r4, r2, r1
	b	.L16949
.LVL17143:
.L17021:
.LBB29932:
	vldr.64	d7, .L17026	@ int
	mov	r1, r9
	mov	r0, r4
.LVL17144:
	mov	r3, r5
	mov	r2, r5
	vstr.64	d7, [sp, #8]	@ int
	str	r5, [sp, #4]
	str	r5, [sp]
	bl	CtrTextures_ensureTilesBut
.LVL17145:
	add	r0, sp, #168
	str	r0, [sp, #12]
	add	r0, sp, #152
	str	r0, [sp, #8]
	add	r0, sp, #136
	str	r0, [sp, #4]
	add	r0, sp, #120
	add	r1, sp, #96
	str	r0, [sp]
	vmov.f32	s1, s28
	vmov.f32	s0, s21
	mov	r3, r5
	mov	r2, r6
	mov	r0, fp
	bl	palDrawFrom
.LVL17146:
	vldr.32	s17, [sp, #120]
	mov	r1, r0
.LVL17147:
	vldr.32	s18, [sp, #136]
	vldr.32	s16, [sp, #152]
	vldr.32	s19, [sp, #168]
	b	.L16943
.LVL17148:
.L17022:
.LBB29911:
.LBB29908:
	add	r3, sp, #168
.LVL17149:
	str	r3, [sp, #12]
	add	r3, sp, #152
.LVL17150:
	str	r3, [sp, #8]
	add	r3, sp, #136
.LVL17151:
	str	r3, [sp, #4]
	add	r3, sp, #120
.LVL17152:
	mov	r1, r9
	str	r3, [sp]
	mov	r2, r4
	mov	r3, r5
.LVL17153:
	mov	r0, fp
	bl	palTileTexSlow
.LVL17154:
	cmp	r5, r0
.LBE29908:
.LBE29911:
	vldr.32	s17, [sp, #120]
.LBB29912:
.LBB29909:
	mov	r1, r0
.LVL17155:
.LBE29909:
.LBE29912:
	vldr.32	s18, [sp, #136]
	vldr.32	s16, [sp, #152]
	vldr.32	s19, [sp, #168]
.LBB29913:
.LBB29910:
	bne	.L16943
	ldr	r5, [r9, #28]
.LVL17156:
	b	.L16945
.L17027:
	.align	3
.L17026:
	.word	1
	.word	0
.LBE29910:
.LBE29913:
.LBE29932:
.LFE558:
	.size	emitPageTiles, .-emitPageTiles
