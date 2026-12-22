@ The dlgtop4 callees whose two pass bodies differ (emitQuad, flushBatch, presentBottom) as GCC emits them in
@ the m0b builds (Old 3DS, New 3DS; dc: the
@ Old drawcheck variant, flushBatch only, its other two are Old's): the ordinary pass (utwindow0.s, section
@ anchors) and the helper pass (dlgwhite2.s, no anchors), .loc and .cfi lines dropped. Sections split by
@ "@@ <model> <pass>". test_utwindow_compile.DlgtopM0b reads it.
@@ old ordinary
emitQuad:
.LVL17144:
.LFB486:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL17145:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL17146:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L16794
.LVL17147:
.L16772:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L16774
	mov	r0, r5
.LVL17148:
	bl	transparentDrawIsNoop
.LVL17149:
	cmp	r0, #0
	bne	.L16771
.L16774:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L16775
	mov	r0, r5
	bl	recordingSurface
.LVL17150:
	cmp	r0, #0
	beq	.L16777
.LBB30001:
	ldr	r3, .L16799+12
	ldrb	r2, [r3, #2031]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16795
.LVL17151:
.L16771:
.LBE30001:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17152:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17153:
.L16775:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL17154:
	cmp	r0, #0
	bne	.L16771
	mov	r0, r5
	bl	recordingSurface
.LVL17155:
	subs	r1, r0, #0
	beq	.L16777
	vldr.32	s3, .L16799
.LVL17156:
	mov	r3, r7
	mov	r0, r5
.LVL17157:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL17158:
	vmov.f32	s1, s3
.LVL17159:
	vmov.f32	s0, s3
.LVL17160:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL17161:
	b	.L16771
.LVL17162:
.L16777:
	vldr.32	s15, .L16799+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L16796
.L16778:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL17163:
	mov	r2, #6
	bl	reserveBatch
.LVL17164:
	subs	r3, r0, #0
	beq	.L16771
.LBB30002:
.LBI30002:
.LBB30003:
	ldr	r2, .L16799+16
	ldrb	r2, [r2]	@ zero_extendqisi2
.LBE30003:
.LBE30002:
	tst	r2, #1
	bne	.L16797
.LVL17165:
.L16779:
	add	r5, r5, #12288
.LVL17166:
	ldr	r2, [r5, #584]	@ float
.LVL17167:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL17168:
	ldr	r0, [r4]	@ unaligned
.LVL17169:
.LBB30004:
.LBI30004:
.LBB30005:
	vstr.32	s18, [r3, #12]
.LVL17170:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL17171:
.LBE30005:
.LBE30004:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL17172:
	ldr	lr, [r4, #4]	@ unaligned
.LVL17173:
.LBB30006:
.LBI30006:
.LBB30007:
	vstr.32	s19, [r3, #36]
.LVL17174:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL17175:
.LBE30007:
.LBE30006:
	ldr	ip, [r6, #8]	@ float
.LVL17176:
	ldr	lr, [r7, #8]	@ float
.LVL17177:
	ldr	r1, [r4, #8]	@ unaligned
.LVL17178:
.LBB30008:
.LBI30008:
.LBB30009:
	vstr.32	s19, [r3, #60]
.LVL17179:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE30009:
.LBE30008:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL17180:
.LBB30011:
.LBB30010:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL17181:
.LBE30010:
.LBE30011:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L16798
	ldr	lr, [r6]	@ float
.LVL17182:
	ldr	r4, [r7]	@ float
.LVL17183:
.LBB30012:
.LBI30012:
.LBB30013:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL17184:
.LBE30013:
.LBE30012:
	ldr	r0, [r6, #8]	@ float
.LVL17185:
	ldr	lr, [r7, #8]	@ float
.LVL17186:
.LBB30014:
.LBI30014:
.LBB30015:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL17187:
.LBE30015:
.LBE30014:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL17188:
.LBB30016:
.LBI30016:
.LBB30017:
	vstr.32	s18, [r3, #132]
.LVL17189:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL17190:
.LBE30017:
.LBE30016:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17191:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17192:
.L16794:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L16772
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L16772
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL17193:
	cmp	r1, #0
	bne	.L16772
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL17194:
	b	.L16771
.LVL17195:
.L16796:
	vldr.32	s15, .L16799+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L16778
.LVL17196:
.L16798:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL17197:
.LBB30018:
.LBI30018:
.LBB30019:
	vstr.32	s18, [r3, #84]
.LVL17198:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL17199:
.LBE30019:
.LBE30018:
	b	.L16771
.LVL17200:
.L16797:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL17201:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL17202:
	ldr	r3, [sp, #12]
	b	.L16779
.LVL17203:
.L16795:
.LBB30020:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L16799+20
.LVL17204:
	strb	r2, [r3, #2031]
.LBE30020:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL17205:
.LBB30021:
	b	logWarn
.LVL17206:
.L16800:
	.align	2
.L16799:
	.word	0
	.word	981467136
	.word	1065353216
	.word	.LANCHOR13
	.word	.LANCHOR6
	.word	.LC466
.LBE30021:
.LFE486:
	.size	emitQuad, .-emitQuad
flushBatch:
.LVL9998:
.LFB442:
	@ args = 0, pretend = 0, frame = 368
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11}
	add	fp, r0, #12288
	ldr	r3, [fp, #3608]
	sub	sp, sp, #436
	str	r3, [sp, #104]
	ldrb	r3, [fp, #3832]	@ zero_extendqisi2
	mov	r10, r0
	cmp	r3, #0
	ldr	r5, [fp, #3604]
	ldr	r7, [fp, #3644]
	bne	.L10245
.LVL9999:
.L9883:
	ldr	r3, [sp, #104]
	subs	r3, r5, r3
.LVL10000:
	str	r3, [sp, #64]
	beq	.L9913
	cmp	r7, #0
	beq	.L9913
	add	r2, r10, #28672
	ldrb	r3, [r2, #936]	@ zero_extendqisi2
.LVL10001:
	str	r2, [sp, #100]
	cmp	r3, #0
	beq	.L9916
	add	r8, r10, #20480
	ldr	r2, [r2, #932]
	ldr	r3, [r8, #348]
	cmp	r2, r3
	beq	.L10246
.L9916:
	ldr	r3, .L10280+12
	ldr	r3, [r3]
	cmp	r3, #0
	beq	.L9952
	ldr	r4, .L10280+16
	ldr	r5, .L10280+20
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	add	r9, r10, #16384
	bls	.L9953
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9954
.L9952:
.LBB21153:
	ldr	r3, .L10280+44
	ldrb	r2, [r3, #-1105]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10247
.L9955:
.LBE21153:
.LBB21154:
.LBB21155:
	mov	r2, #0
	mov	r3, #1
.LBE21155:
.LBE21154:
	ldr	r1, [fp, #3604]
.LBB21158:
.LBB21156:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
.LBE21156:
.LBE21158:
	str	r1, [fp, #3608]
.LVL10002:
.LBB21159:
.LBI21154:
.LBB21157:
	ldr	r1, [fp, #3644]
	cmp	r0, r2
	str	r1, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
.LBE21157:
.LBE21159:
.LBB21160:
.LBB21161:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
.LVL10003:
.L9882:
.LBE21161:
.LBE21160:
	add	sp, sp, #436
	@ sp needed
	vldm	sp!, {d8-d11}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL10004:
.L9954:
.LBB21165:
.LBI21165:
.LBB21166:
.LBB21167:
.LBI21167:
.LBB21168:
	add	r3, r10, #20480
	ldr	r1, [r3, #356]
	ldr	r2, [r3, #348]
	cmp	r1, r2
.LVL10005:
	ldreq	r6, [r3, #352]
	movne	r6, #9
	addeq	r6, r6, #9
	bl	CtrGpu_queueCapacity
.LVL10006:
.LBE21168:
.LBE21167:
	cmp	r0, r6
	bcs	.L10248
.L9958:
.LBB21169:
	ldr	r3, .L10280+44
	ldrb	r2, [r3, #-1104]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10249
.L9962:
.LBE21169:
.LVL10007:
.LBB21170:
.LBI21170:
.LBB21171:
	mov	r0, r10
	add	r1, sp, #272
	bl	endFrameEarly
.LVL10008:
	mov	r0, r10
	add	r1, sp, #272
	bl	resumeFrame
.LVL10009:
.L9953:
.LBE21171:
.LBE21170:
.LBE21166:
.LBE21165:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	CtrDrawpath_batch
.LVL10010:
	cmp	r0, #0
	bne	.L9963
	ldr	r3, [sp, #100]
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10250
	add	r8, r10, #20480
	ldrb	r3, [r8, #2320]	@ zero_extendqisi2
	sub	r2, r3, #1
	cmp	r3, #4
	cmpne	r2, #1
	bls	.L10251
	mov	r0, r10
	bl	prophecyBatches
.LVL10011:
	cmp	r0, #0
	bne	.L10252
	ldrb	r3, [r8, #1639]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10253
	ldrb	r3, [r8, #2160]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10254
	ldrb	r4, [r8, #2280]	@ zero_extendqisi2
	cmp	r4, #0
	bne	.L10255
	ldrb	r5, [r8, #2401]	@ zero_extendqisi2
	cmp	r5, #0
	bne	.L10256
	ldr	r3, [fp, #3660]
	cmp	r3, #1
	bhi	.L10257
	ldr	r3, [sp, #100]
.LBB21181:
.LBB21182:
	ldr	r7, [fp, #3644]
.LBE21182:
.LBE21181:
	ldr	r3, [r3, #564]
	str	r3, [sp, #72]
	cmp	r3, #0
.LBB21456:
.LBB21457:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBE21457:
.LBE21456:
	beq	.L10023
.LVL10012:
.LBB21633:
.LBI21633:
.LBB21634:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB21635:
.LBB21636:
	ldr	r2, [r7, #12]
.LBE21636:
.LBE21635:
	lsrne	r3, r3, #5
.LVL10013:
.LBB21639:
.LBI21635:
.LBB21637:
	rsb	r3, r3, #0
.LVL10014:
	and	r3, r3, #6
.LVL10015:
	bic	r2, r2, #6
	orr	r2, r2, r3
.LBE21637:
.LBE21639:
.LBB21640:
.LBB21641:
	ldr	r1, [sp, #72]
.LBE21641:
.LBE21640:
.LBB21643:
.LBB21638:
	str	r2, [r7, #12]
.LVL10016:
.LBE21638:
.LBE21643:
.LBB21644:
.LBI21640:
.LBB21642:
	ldr	r2, [r1, #12]
	add	r4, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	add	r6, r10, #16000
	str	r5, [sp, #80]
	add	r5, r10, #16064
	str	r4, [sp, #68]
	str	r4, [sp, #76]
	str	r3, [r1, #12]
.LVL10017:
.LBE21642:
.LBE21644:
.LBB21645:
	add	r6, r6, #60
	add	r5, r5, #12
.LVL10018:
.L10026:
	mov	ip, r4
	ldr	lr, [r6, #4]!
	add	r4, r4, #20
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
	cmp	r6, r5
	str	r3, [ip]
	bne	.L10026
.LBE21645:
.LBB21646:
.LBB21647:
	mov	r3, #0
	str	r3, [sp, #288]
	mov	r3, #512
.LBE21647:
.LBE21646:
	add	r4, r10, #24576
.LBB21651:
.LBB21648:
	str	r3, [sp, #276]
.LBE21648:
.LBE21651:
	ldrb	r3, [r4, #1464]	@ zero_extendqisi2
.LBB21652:
.LBB21653:
	mov	r2, #4
.LBE21653:
.LBE21652:
	cmp	r3, #2
.LBB21656:
.LBB21657:
	ldr	r3, .L10280+24
	add	r1, sp, #272
	strh	r3, [r1]	@ movhi
.LBE21657:
.LBE21656:
.LBB21659:
.LBB21660:
	movne	r3, #3
.LBE21660:
.LBE21659:
.LBB21661:
.LBB21662:
	addeq	r1, sp, #280
	addeq	r1, r1, #2
.LBE21662:
.LBE21661:
.LBB21665:
.LBB21654:
	str	r2, [sp, #280]
.LBE21654:
.LBE21665:
.LBB21666:
.LBB21663:
	strheq	r2, [r1]	@ movhi
	add	r2, sp, #272
	strh	r3, [r2, #2]	@ movhi
.LBE21663:
.LBE21666:
.LBB21667:
.LBB21668:
	ldrb	r3, [r4, #1477]	@ zero_extendqisi2
	add	r2, r2, #2
	cmp	r3, #0
.LBE21668:
.LBE21667:
.LBB21693:
.LBB21649:
	ldr	r5, [sp, #80]
.LBE21649:
.LBE21693:
.LVL10019:
.LBB21694:
.LBI21646:
.LBB21650:
.LBE21650:
.LBE21694:
.LBB21695:
.LBI21656:
.LBB21658:
.LBE21658:
.LBE21695:
.LBB21696:
.LBI21652:
.LBB21655:
.LBE21655:
.LBE21696:
.LBB21697:
.LBI21697:
.LBB21698:
.LBE21698:
.LBE21697:
.LBB21699:
.LBI21661:
.LBB21664:
.LBE21664:
.LBE21699:
.LBB21700:
.LBI21667:
.LBB21691:
	beq	.L10028
	mov	r0, r10
	bl	palWeightNow
.LVL10020:
	mov	r3, #0
	ldr	r1, [r4, #1468]
	add	r2, r4, #1472
	cmp	r1, #255
	vstr.32	s0, [r2, #8]
	vmov.f32	s15, s0
	strb	r3, [r4, #1477]
	bhi	.L10028
.LBB21669:
.LVL10021:
.LBB21670:
.LBI21670:
.LBB21671:
	vcmp.f32	s0, #0
.LBE21671:
.LBE21670:
	mov	r3, #12
.LBB21685:
.LBB21680:
	vmrs	APSR_nzcv, FPSCR
.LBE21680:
.LBE21685:
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldrb	r3, [r3, #204]	@ zero_extendqisi2
.LBB21686:
.LBB21681:
	bls	.L10230
.LVL10022:
.LBB21672:
.LBI21672:
.LBB21673:
	vldr.32	s14, .L10280
	vcmp.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10231
	vldr.32	s13, .L10280+4
	vldr.32	s14, .L10280+8
	vmla.f32	s14, s0, s13
	vcvt.u32.f32	s14, s14
	vstr.32	s14, [sp, #80]	@ int
	ldrb	r5, [sp, #80]	@ zero_extendqisi2
.LVL10023:
.LBE21673:
.LBE21672:
.LBE21681:
.LBE21686:
	cmp	r5, r3
	beq	.L10033
.LVL10024:
.L10061:
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldr	r0, [r3, #208]
	ldr	r2, [r8, #348]
	add	r0, r0, #30
	cmp	r0, r2
	addhi	r0, r2, #60
	strhi	r0, [r3, #212]
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	str	r2, [r3, #208]
	strb	r5, [r3, #204]
.L10028:
.LBE21669:
	add	r4, r4, #1472
	vldr.32	s15, [r4, #8]
.LVL10025:
.LBE21691:
.LBE21700:
.LBB21701:
.LBI21701:
.LBB21702:
	vcmp.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	bls	.L10035
.LVL10026:
.LBB21703:
.LBI21703:
.LBB21704:
	vldr.32	s14, .L10280
	vcmp.f32	s15, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10037
.LVL10027:
.L10033:
	vldr.32	s13, .L10280+4
	vldr.32	s14, .L10280+8
	vmla.f32	s14, s15, s13
.LBE21704:
.LBE21703:
.LBE21702:
.LBE21701:
	vcvt.u32.f32	s15, s14
.LVL10028:
	vmov	r3, s15	@ int
	lsl	r3, r3, #24
.LVL10029:
.L10062:
.LBB21705:
.LBI21705:
.LBB21706:
.LBE21706:
.LBE21705:
	ldr	r8, [sp, #68]
	add	r6, sp, #292
.LBB21708:
.LBB21707:
	str	r3, [sp, #284]
.LVL10030:
.LBE21707:
.LBE21708:
	ldmia	r8!, {r0, r1, r2, r3}
	stmia	r6!, {r0, r1, r2, r3}
	ldr	r3, [r8]
	add	r4, sp, #312
	str	r3, [r6]
.LVL10031:
.LBB21709:
.LBI21709:
.LBB21710:
	ldr	r3, .L10280+108
.LBE21710:
.LBE21709:
	add	r5, sp, #172
.LBB21712:
.LBB21711:
	str	r3, [sp, #292]
.LVL10032:
.LBE21711:
.LBE21712:
	ldmia	r5!, {r0, r1, r2, r3}
	stmia	r4!, {r0, r1, r2, r3}
	ldr	r3, [r5]
	add	ip, sp, #332
	add	lr, sp, #192
	str	r3, [r4]
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
.LBB21713:
.LBB21714:
.LBB21715:
.LBB21716:
	mov	r4, #1
.LBE21716:
.LBE21715:
.LBE21714:
.LBE21713:
	str	r3, [ip]
	ldr	r5, [sp, #100]
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL10033:
	mov	r3, r5
	ldr	lr, [r3, #580]	@ float
.LVL10034:
	add	r3, r3, #540
	ldrsb	r3, [r3]
.LVL10035:
.LBB21724:
.LBB21721:
	ldr	r2, .L10280+128
.LBB21719:
.LBB21717:
	ldr	ip, .L10280+124
.LBE21717:
.LBE21719:
.LBE21721:
.LBE21724:
	mov	r1, r7
	ldr	r6, [r5, #572]	@ float
	ldr	r7, [r5, #568]	@ float
.LVL10036:
	ldr	r5, [r5, #576]	@ float
.LVL10037:
.LBB21725:
.LBI21713:
.LBB21722:
.LBB21720:
.LBI21715:
.LBB21718:
	strb	r4, [ip, r3]
.LVL10038:
.LBE21718:
.LBE21720:
.LBE21722:
.LBE21725:
	mov	r0, #0
.LBB21726:
.LBB21723:
	add	r3, r2, r3, lsl #4
.LVL10039:
	str	r5, [r3, #4]	@ float
	str	r7, [r3, #12]	@ float
	str	r6, [r3, #8]	@ float
	str	lr, [r3]	@ float
.LVL10040:
.LBE21723:
.LBE21726:
	bl	C3D_TexBind
.LVL10041:
	mov	r0, r4
	ldr	r1, [sp, #72]
	bl	C3D_TexBind
.LVL10042:
.LBB21727:
	mov	r4, #0
	add	r5, sp, #272
.LVL10043:
.L10039:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10044:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10045:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL10046:
	bne	.L10039
.LBE21727:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10040
.LVL10047:
.LBB21728:
.LBI21728:
.LBB21729:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10040
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10258
.LVL10048:
.L10040:
.LBE21729:
.LBE21728:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10049:
.L10041:
.LBB21730:
	mov	r4, #0
.LVL10050:
	ldr	r5, [sp, #76]
.LVL10051:
.L10042:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10052:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10053:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL10054:
	bne	.L10042
.LVL10055:
.L10243:
.LBE21730:
	mov	r4, #0
	ldr	r3, .L10280+60
	ldr	r0, [fp, #3768]
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
	bl	C3D_BindProgram
.LVL10056:
	strb	r4, [r9, #3209]
.L9963:
.LBE21634:
.LBE21633:
	mov	r2, #1
	ldr	r3, [r9, #3512]
	strb	r2, [r9, #3540]
	cmp	r3, #0
	ldrge	r1, [r9, #3420]
	addge	r3, r3, r3, lsl #5
	addge	r3, r1, r3, lsl #3
	strb	r2, [r9, #3552]
	strbge	r2, [r3, #41]
.LBB21733:
.LBB21734:
	mov	r2, #1
	mov	r1, #0
.LBE21734:
.LBE21733:
	ldr	r3, [fp, #3604]
	ldr	r0, [sp, #100]
	str	r3, [fp, #3608]
	ldr	r3, [r0, #784]
	add	r3, r3, r2
	str	r3, [r0, #784]
.LVL10057:
.LBB21736:
.LBI21733:
.LBB21735:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
	ldr	r3, [fp, #3644]
	cmp	r0, r1
	str	r3, [fp, #3648]
	str	r2, [fp, #3660]
	strb	r2, [fp, #3664]
	strb	r1, [fp, #3772]
.LBE21735:
.LBE21736:
.LBB21737:
.LBB21162:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L9882
.LVL10058:
.L9913:
.LBE21162:
.LBE21737:
.LBB21738:
.LBB21163:
	mov	r2, #0
	mov	r3, #1
.LVL10059:
	ldrb	r1, [fp, #3630]	@ zero_extendqisi2
.LBE21163:
.LBE21738:
	str	r5, [fp, #3608]
.LVL10060:
.LBB21739:
.LBI21160:
.LBB21164:
	cmp	r1, r2
	str	r7, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L9882
.LVL10061:
.L10245:
.LBE21164:
.LBE21739:
.LBB21740:
.LBI21740:
.LBB21741:
	mov	ip, #0
	add	r2, fp, #3616
	strb	ip, [fp, #3832]
.LVL10062:
	ldrh	r2, [r2, #13]	@ unaligned
	add	r1, r0, #15936
	str	r2, [sp, #128]
	mov	r2, r1
	add	lr, r0, #28672
	ldr	r0, [fp, #3660]
.LVL10063:
	ldr	r2, [r2, #8]	@ unaligned
	str	r0, [sp, #108]
.LVL10064:
	ldrb	r0, [fp, #3664]	@ zero_extendqisi2
	str	r1, [sp, #116]
	str	r0, [sp, #120]
	ldrb	r0, [fp, #3772]	@ zero_extendqisi2
	add	r3, sp, #272
	str	r0, [sp, #124]
	ldr	r0, [r1]	@ unaligned
	ldr	r1, [r1, #4]	@ unaligned
	ldr	r4, [fp, #3836]
	ldr	r6, [fp, #3840]
	str	r3, [sp, #132]
	stmia	r3!, {r0, r1, r2}
.LVL10065:
	ldr	r3, [lr, #564]
	cmp	r4, #1
	str	lr, [sp, #100]
	str	r6, [sp, #96]
	str	r3, [sp, #112]
.LVL10066:
	bls	.L9884
.LBB21742:
.LVL10067:
	cmp	r6, ip
	beq	.L9886
	add	r8, r10, #16192
	add	r8, r8, #8
.LVL10068:
	str	r7, [sp, #80]
.LBB21743:
.LBB21744:
	mov	r6, ip
	mov	r7, r8
	mov	r9, r5
	add	r3, r10, #19200
.LVL10069:
	str	r3, [sp, #88]
	ldrb	r2, [r8, #16]	@ zero_extendqisi2
.LBB21745:
.LBB21746:
	add	r3, r10, #16384
.LBE21746:
.LBE21745:
.LBE21744:
.LBE21743:
	str	ip, [sp, #84]
.LBB21769:
.LBB21766:
.LBB21761:
.LBB21756:
	str	r3, [sp, #92]
	str	r4, [sp, #76]
.LVL10070:
.L9887:
.LBE21756:
.LBE21761:
	cmp	r2, r6
	bls	.L10259
.L9904:
	ldr	r0, [r8, #4]!
.LVL10071:
.LBB21762:
.LBI21745:
.LBB21757:
	ldrb	r1, [r0, #4]	@ zero_extendqisi2
	and	r1, r1, #15
.LVL10072:
	add	r3, r1, #15
	and	r3, r3, #15
	cmp	r3, #2
	bls	.L10241
	cmp	r1, #12
	beq	.L10241
	ands	r3, r1, #11
	bne	.L10237
	ldr	r5, [r0]
	cmp	r5, #0
	beq	.L10237
.LBE21757:
.LBE21762:
	ldr	ip, [fp, #3852]
.LBB21763:
.LBB21758:
	ldr	lr, [ip, #20]
	ldr	r2, [ip, #24]
	mul	lr, r2, lr
.LVL10073:
.LBB21747:
	cmp	lr, #0
	ble	.L10237
	ldr	r2, [ip, #28]
	b	.L9893
.L10281:
	.align	2
.L10280:
	.word	1065353216
	.word	1132396544
	.word	1056964608
	.word	gpuCmdBuf
	.word	gpuCmdBufOffset
	.word	gpuCmdBufSize
	.word	3651
	.word	-1030792151
	.word	.LC298
	.word	.LC306
	.word	.LC302
	.word	.LANCHOR13
	.word	.LC297
	.word	921140
	.word	3892
	.word	__C3D_Context
	.word	921155
	.word	983295
	.word	-8355712
	.word	.LC293
	.word	.LC300
	.word	.LC305
	.word	.LC291
	.word	.LC292
	.word	.LC299
	.word	.LC304
	.word	.LC307
	.word	983055
	.word	196611
	.word	6227188
	.word	65540
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	-831624408
	.word	1315859240
	.word	.LC96
	.word	.LC294
	.word	.LC295
	.word	.LC296
	.word	.LC301
	.word	65537
	.word	5505108
	.word	15663343
.LVL10074:
.L10260:
	add	r3, r3, #1
.LVL10075:
	cmp	lr, r3
	add	r2, r2, #60
	beq	.L10237
.LVL10076:
.L9893:
	cmp	r0, r2
	bne	.L10260
.LBE21747:
.LVL10077:
	ldr	r2, [r10, #736]
.LBB21748:
	mov	r4, #0
.LBE21748:
	sub	r2, ip, r2
	ldr	ip, .L10280+28
	asr	r2, r2, #2
	mul	r2, ip, r2
.LVL10078:
.LBB21751:
	ldrh	ip, [r0, #8]
	ldrh	lr, [r0, #10]
.LVL10079:
	str	ip, [sp, #64]
	ldr	ip, [sp, #88]
	str	r0, [sp, #68]
	add	ip, ip, #68
	str	r5, [sp, #72]
	b	.L9896
.LVL10080:
.L9894:
	add	r4, r4, #1
.LVL10081:
	cmp	r4, #16
	add	ip, ip, #20
	beq	.L10261
.LVL10082:
.L9896:
.LBB21749:
.LBE21749:
.LBB21750:
	ldr	r0, [ip]
	cmp	r2, r0
	bne	.L9894
	ldr	r0, [ip, #4]
	cmp	r0, r3
	bne	.L9894
	ldr	r0, [ip, #8]
	cmp	r0, r1
	bne	.L9894
	ldrh	r0, [ip, #12]
	cmp	r0, lr
	bne	.L9894
	ldrh	r0, [ip, #14]
	ldr	r5, [sp, #64]
	cmp	r0, r5
	bne	.L9894
.LVL10083:
	add	r3, r4, r4, lsl #2
.LVL10084:
	add	r3, r10, r3, lsl #2
	add	r3, r3, #19200
	ldrb	ip, [r3, #84]	@ zero_extendqisi2
	b	.L9895
.LVL10085:
.L10237:
.LBE21750:
.LBE21751:
.LBE21758:
.LBE21763:
.LBE21766:
.LBE21769:
.LBE21742:
.LBB21772:
	ldr	r3, .L10280+44
	mov	r5, r9
	ldrb	r2, [r3, #-1106]	@ zero_extendqisi2
	ldr	r4, [sp, #76]
	cmp	r2, #0
	ldr	r7, [sp, #80]
.LBE21772:
.LBB21773:
	bne	.L9886
	mov	r2, #1
	mov	r1, r4
	ldr	r0, .L10280+32
	strb	r2, [r3, #-1106]
	bl	logWarn
.LVL10086:
.LBE21773:
	ldr	r3, [fp, #3840]
.LBB21774:
	ldr	r4, [fp, #3836]
.LBE21774:
	str	r3, [sp, #96]
.L9884:
.LBB21775:
.LVL10087:
	cmp	r4, #0
	beq	.L9911
.LVL10088:
.L9886:
	mov	r4, #0
	ldr	r2, [sp, #96]
.L9912:
.LVL10089:
	mov	r1, #0
	mov	r0, r10
	bl	addHoldDraw
.LVL10090:
	ldr	r3, [fp, #3836]
	add	r4, r4, #1
.LVL10091:
	cmp	r4, r3
.LBE21775:
	ldr	r2, [fp, #3840]
.LBB21776:
	bcc	.L9912
	str	r2, [sp, #96]
.LVL10092:
.L9911:
.LBE21776:
	mov	r0, r10
	ldr	r1, [sp, #96]
	ldr	r2, [fp, #3844]
	bl	addHoldDraw
.LVL10093:
	mov	r2, #0
	str	r2, [fp, #3836]
	str	r2, [fp, #3840]
	str	r2, [fp, #3844]
	ldr	r2, [sp, #104]
	ldr	r1, [sp, #112]
	str	r2, [fp, #3608]
	ldr	r2, [sp, #100]
	ldr	r3, [sp, #132]
	str	r5, [fp, #3604]
	str	r7, [fp, #3644]
	str	r1, [r2, #564]
	ldmia	r3!, {r0, r1, r2}
	ldr	r3, [sp, #116]
	add	ip, fp, #3616
	str	r0, [r3]	@ unaligned
	str	r1, [r3, #4]	@ unaligned
	str	r2, [r3, #8]	@ unaligned
	ldr	r3, [sp, #108]
	str	r3, [fp, #3660]
	ldr	r3, [sp, #120]
	strb	r3, [fp, #3664]
	ldr	r3, [sp, #124]
	strb	r3, [fp, #3772]
	ldr	r3, [sp, #128]
	strh	r3, [ip, #13]	@ unaligned
.LVL10094:
	b	.L9883
.LVL10095:
.L10247:
.LBE21741:
.LBE21740:
.LBB21795:
	mov	r2, #1
	ldr	r0, .L10280+36
	strb	r2, [r3, #-1105]
	bl	logWarn
.LVL10096:
	b	.L9955
.L10246:
.LBE21795:
.LBB21796:
.LBB21797:
	vldr.32	s13, .L10280+132
	vldr.32	s12, .L10280+136
	vmov.f32	s11, s13
	vmov.f32	s10, s12
	ldr	r3, [sp, #104]
	ldr	r2, [fp, #3600]
	add	r3, r3, r3, lsl #1
	add	r1, r5, r5, lsl #1
	add	r3, r2, r3, lsl #3
	add	r2, r2, r1, lsl #3
.L9917:
.LVL10097:
.LBB21798:
.LBB21799:
	vldr.32	s14, [r3]
.LVL10098:
	vcmpe.f32	s14, s10
	vldr.32	s15, [r3, #4]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s14
	vmovle.f32	s10, s14
.LVL10099:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s12
	vmovle.f32	s11, s14
.LVL10100:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s15
	vmovle.f32	s12, s15
.LVL10101:
	vmrs	APSR_nzcv, FPSCR
.LBE21799:
	add	r3, r3, #24
.LVL10102:
	vmovle.f32	s13, s15
.LVL10103:
	cmp	r2, r3
	bne	.L9917
.LVL10104:
.LBE21798:
.LBB21800:
	ldr	r3, [fp, #3660]
.LVL10105:
	cmp	r3, #0
	beq	.L9918
.LVL10106:
	ldr	r2, [fp, #3648]
	cmp	r3, #1
	str	r2, [sp, #136]
.LVL10107:
	beq	.L10067
.LVL10108:
	ldr	r2, [fp, #3652]
	cmp	r3, #2
	str	r2, [sp, #140]
.LVL10109:
	beq	.L10068
.LVL10110:
	ldr	r3, [fp, #3656]
	mov	r1, #2
	str	r3, [sp, #144]
.LVL10111:
	mov	r3, #3
.LVL10112:
.L9919:
.LBE21800:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	streq	r3, [sp, #76]
	beq	.L9922
	add	r1, r1, #2
	str	r1, [sp, #76]
.L9920:
.LVL10113:
	add	r3, sp, r3, lsl #2
.LVL10114:
	str	r2, [r3, #136]
.LBB21801:
.LVL10115:
.L9922:
.LBB21802:
	vcvt.f64.f32	d7, s10
	vmov.f64	d10, d7
	vcvt.f64.f32	d7, s11
	vmov.f64	d9, d7
	vcvt.f64.f32	d7, s12
	vmov.f64	d11, d7
	vcvt.f64.f32	d7, s13
.LBE21802:
	mov	r7, #0
.LBB21848:
	vmov.f64	d8, d7
.LBB21803:
.LBB21804:
	add	r3, r10, #15808
	add	r3, r3, #56
	str	r3, [sp, #80]
	add	r3, sp, #136
	str	r3, [sp, #72]
	add	r3, sp, #152
	add	r6, sp, #272
	add	r9, r10, #16384
	str	r3, [sp, #68]
	str	fp, [sp, #88]
.LVL10116:
.L9951:
.LBE21804:
.LBE21803:
	ldr	r3, [sp, #72]
	ldr	r4, [r3], #4
	str	r3, [sp, #72]
.LVL10117:
.LBB21841:
.LBI21803:
.LBB21834:
	ldr	r3, [sp, #80]
	cmp	r4, r3
	beq	.L9923
.LVL10118:
.LBB21805:
	ldr	ip, [r10, #740]
	cmp	ip, #0
	movne	r2, #0
	ldrne	r3, [r10, #736]
	beq	.L9925
.LVL10119:
.L9935:
.LBB21806:
	ldrb	r1, [r3]	@ zero_extendqisi2
	cmp	r1, #0
	beq	.L9927
	ldr	r5, [r3, #28]
	cmp	r5, #0
	beq	.L9927
.LVL10120:
.LBB21807:
	ldr	lr, [r3, #20]
	ldr	r1, [r3, #24]
	mul	lr, r1, lr
	cmp	lr, #0
	movgt	r0, #0
	ble	.L9927
.LVL10121:
.L9931:
.LBB21808:
.LBE21808:
.LBB21809:
	cmp	r4, r5
	ldr	r1, [r5, #52]
	beq	.L9929
	cmp	r4, r1
	beq	.L10071
.LBE21809:
	add	r0, r0, #1
.LVL10122:
	cmp	r0, lr
	add	r5, r5, #60
.LVL10123:
	bne	.L9931
.LVL10124:
.L9927:
.LBE21807:
.LBE21806:
	add	r2, r2, #1
.LVL10125:
	cmp	r2, ip
	add	r3, r3, #100
.LVL10126:
	bne	.L9935
.LVL10127:
.L9925:
.LBE21805:
.LBB21816:
	ldr	r3, [sp, #100]
	ldr	r3, [r3, #464]
	cmp	r3, #0
	beq	.L9936
	mov	r2, #0
	ldr	r1, [r3, #-16]
	sub	r3, r3, #4
.LBB21817:
.LBB21818:
.LVL10128:
.LBE21818:
.LBE21817:
	cmp	r1, r2
	ble	.L9936
.L9943:
.LBB21824:
	ldr	r5, [r3, #4]!
.LVL10129:
.LBB21819:
	add	ip, r5, #28
	cmp	r4, ip
	add	r0, r5, #52
	beq	.L10074
.LVL10130:
.LBE21819:
.LBE21824:
.LBB21825:
.LBB21820:
	cmp	r4, r0
	beq	.L10262
.LBE21820:
.LBE21825:
	add	r2, r2, #1
.LVL10131:
.LBB21826:
.LBB21821:
.LBE21821:
.LBE21826:
	cmp	r1, r2
	bgt	.L9943
.LVL10132:
.L9936:
.LBE21816:
.LBB21829:
	ldr	r1, [r9, #3424]
	cmp	r1, #0
	beq	.L9947
	ldr	r2, [r9, #3420]
	mov	r3, #0
	add	r2, r2, #12
	b	.L9946
.LVL10133:
.L9944:
	add	r3, r3, #1
.LVL10134:
	cmp	r3, r1
	add	r2, r2, #264
	beq	.L9947
.LVL10135:
.L9946:
	cmp	r4, r2
	bne	.L9944
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L10280+40
	bl	snprintf
.LVL10136:
.L9945:
.LBE21829:
.LBE21834:
.LBE21841:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10137:
	mov	r2, #40
	mov	r5, r0
.LVL10138:
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10139:
	bl	memset
.LVL10140:
	b	.L9926
.LVL10141:
.L10241:
.LBE21848:
.LBE21801:
.LBE21797:
.LBE21796:
.LBB21864:
.LBB21794:
.LBB21777:
.LBB21770:
.LBB21767:
	add	r6, r6, #1
.LVL10142:
	cmp	r2, r6
	bhi	.L9904
.L10259:
.LBE21767:
.LBE21770:
	ldr	r3, [sp, #84]
	ldr	r2, [sp, #96]
	add	r3, r3, #1
	cmp	r3, r2
	str	r3, [sp, #84]
.LVL10143:
	beq	.L9905
	add	r7, r7, #24
	mov	r8, r7
.LBB21771:
.LBB21768:
	mov	r6, #0
.LVL10144:
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	b	.L9887
.LVL10145:
.L10261:
.LBB21764:
.LBB21759:
	ldr	ip, [sp, #64]
	cmp	r1, #0
	mul	lr, ip, lr
	ldr	r0, [sp, #68]
	ldr	r5, [sp, #72]
.LVL10146:
	beq	.L9897
.LVL10147:
.LBB21752:
.LBB21753:
	cmp	lr, #0
	movne	r4, #0
.LVL10148:
	subne	r5, r5, #2
	strne	r8, [sp, #64]
	beq	.L9899
.LVL10149:
.L9903:
	ldrh	ip, [r5, #2]!
	add	r4, r4, #1
.LVL10150:
	add	ip, ip, #1
	tst	ip, #14
	moveq	ip, #1
	movne	ip, #0
.LVL10151:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L9903
.LVL10152:
.L10240:
	ldr	r8, [sp, #64]
.LVL10153:
.L9901:
.LBE21753:
.LBE21752:
	ldr	r5, [sp, #92]
	ldr	lr, [r5, #3204]
.LVL10154:
	add	r4, lr, #1
	and	lr, lr, #15
.LVL10155:
	add	lr, lr, lr, lsl #2
.LVL10156:
	add	lr, r10, lr, lsl #2
	str	r4, [r5, #3204]
.LVL10157:
	add	lr, lr, #19200
	ldrh	r4, [r0, #10]
.LVL10158:
	ldrh	r0, [r0, #8]
	strd	r2, [lr, #68]
.LVL10159:
	str	r1, [lr, #76]
	strh	r4, [lr, #80]	@ movhi
	strh	r0, [lr, #82]	@ movhi
	strb	ip, [lr, #84]
.LVL10160:
.L9895:
.LBE21759:
.LBE21764:
	cmp	ip, #0
	beq	.L10237
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	add	r6, r6, #1
.LVL10161:
	b	.L9887
.LVL10162:
.L9897:
.LBB21765:
.LBB21760:
.LBB21754:
.LBB21755:
	cmp	lr, #0
	movne	r4, r1
.LVL10163:
	subne	r5, r5, #4
	strne	r8, [sp, #64]
	beq	.L9899
.LVL10164:
.L9902:
	ldr	ip, [r5, #4]!
	add	r4, r4, #1
.LVL10165:
	add	ip, ip, #1
	tst	ip, #254
	moveq	ip, #1
	movne	ip, #0
.LVL10166:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L9902
	b	.L10240
.LVL10167:
.L9899:
.LBE21755:
.LBE21754:
	mov	ip, #1
	b	.L9901
.LVL10168:
.L9905:
.LBE21760:
.LBE21765:
.LBE21768:
.LBE21771:
.LBE21777:
.LBB21778:
	ldr	r2, .L10280+44
	mov	r5, r9
	ldrb	r3, [r2, #-1107]	@ zero_extendqisi2
.LVL10169:
	ldr	r4, [sp, #76]
	cmp	r3, #0
	ldr	r7, [sp, #80]
.LBE21778:
.LVL10170:
.LBB21779:
	bne	.L9910
	b	.L10263
.LVL10171:
.L10264:
.LBE21779:
.LBB21780:
.LBB21781:
	bl	C3D_GetTexEnv
.LVL10172:
	mov	r3, #4
	mov	r2, #2
	mov	r6, r3
.LVL10173:
.L9908:
.LBB21782:
.LBI21782:
.LBB21783:
	strh	r2, [r0, #16]	@ movhi
.LVL10174:
.LBE21783:
.LBE21782:
	mov	r1, #0
	mov	r0, r10
	ldr	r2, [fp, #3840]
	strb	r3, [fp, #3833]
	bl	addHoldDraw
.LVL10175:
.LBE21781:
	subs	r4, r4, r6
.LVL10176:
	beq	.L9906
.LVL10177:
.L9910:
.LBB21788:
	cmp	r4, #3
	mov	r0, #0
	bhi	.L10264
.LVL10178:
	cmp	r4, #1
	beq	.L10265
	bl	C3D_GetTexEnv
.LVL10179:
	mov	r3, #2
	mov	r2, #1
	mov	r6, r3
	b	.L9908
.L10265:
.LVL10180:
	bl	C3D_GetTexEnv
.LVL10181:
.LBB21786:
.LBB21784:
	mov	r1, #0
.LBE21784:
.LBE21786:
	ldr	r2, [fp, #3840]
.LBB21787:
.LBB21785:
	strh	r1, [r0, #16]	@ movhi
.LVL10182:
.LBE21785:
.LBE21787:
	mov	r0, r10
	strb	r4, [fp, #3833]
	bl	addHoldDraw
.LVL10183:
.LBE21788:
.L9906:
.LBE21780:
	mov	r0, #0
	bl	C3D_GetTexEnv
.LVL10184:
.LBB21789:
.LBI21789:
.LBB21790:
	mov	r3, #0
	strh	r3, [r0, #16]	@ movhi
.LVL10185:
.LBE21790:
.LBE21789:
	mov	r3, #1
	strb	r3, [fp, #3833]
	ldr	r3, [fp, #3840]
	str	r3, [sp, #96]
	b	.L9911
.LVL10186:
.L10263:
.LBB21791:
	mov	r3, #1
	mov	r1, r4
	ldr	r0, .L10280+48
	strb	r3, [r2, #-1107]
	bl	logWarn
.LVL10187:
.LBE21791:
.LBB21792:
	ldr	r4, [fp, #3836]
.LBE21792:
.LBB21793:
.LVL10188:
	cmp	r4, #0
	bne	.L9910
	b	.L9906
.LVL10189:
.L10250:
.LBE21793:
.LBE21794:
.LBE21864:
.LBB21865:
.LBI21181:
.LBB21453:
	add	r8, sp, #272
.LBB21183:
	mov	r4, r0
.LBE21183:
	mov	r5, r8
.LBB21196:
.LBB21184:
.LBB21185:
	mov	r6, r0
.LBE21185:
.LBE21184:
.LBE21196:
	ldr	r2, [fp, #3644]
	add	r7, sp, #152
.LBB21197:
.LBB21198:
	ldr	r3, [r2, #12]
.LBE21198:
.LBE21197:
	str	r2, [sp, #72]
.LVL10190:
.LBB21200:
.LBI21197:
.LBB21199:
	bic	r3, r3, #6
	str	r3, [r2, #12]
.LVL10191:
.LBE21199:
.LBE21200:
	ldr	r3, [sp, #100]
.LBB21201:
.LBB21191:
.LBB21186:
	str	r7, [sp, #76]
.LBE21186:
.LBE21191:
.LBE21201:
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	str	r3, [sp, #68]
.LVL10192:
.LBB21202:
.L9965:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10193:
	mov	lr, r7
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r5, r5, #20
	str	r3, [lr]
.LBB21192:
.LBI21184:
.LBB21187:
	ldr	r3, .L10280+108
.LBE21187:
.LBE21192:
	add	r4, r4, #1
.LVL10194:
.LBB21193:
.LBB21188:
	str	r3, [r5, #-20]
	mvn	r3, #0
.LBE21188:
.LBE21193:
	cmp	r4, #6
.LBB21194:
.LBB21189:
	stmdb	r5, {r3, r6}
.LBE21189:
.LBE21194:
	add	r7, r7, #20
.LBB21195:
.LBB21190:
	str	r6, [r5, #-16]
	str	r6, [r5, #-12]
.LBE21190:
.LBE21195:
.LVL10195:
	bne	.L9965
.LBE21202:
	ldr	r3, [sp, #68]
	ldr	r7, [sp, #76]
	cmp	r3, #2
	beq	.L10266
.LVL10196:
.LBB21203:
.LBI21203:
.LBB21204:
.LBI21204:
.LBB21205:
.LBE21205:
.LBE21204:
.LBB21209:
.LBI21209:
.LBB21210:
.LBE21210:
.LBE21209:
.LBB21212:
.LBI21212:
.LBB21213:
.LBE21213:
.LBE21212:
.LBB21216:
.LBI21216:
.LBB21217:
.LBE21217:
.LBE21216:
.LBE21203:
.LBB21228:
.LBI21228:
.LBB21229:
.LBI21229:
.LBB21230:
.LBE21230:
.LBE21229:
.LBB21234:
.LBI21234:
.LBB21235:
.LBE21235:
.LBE21234:
.LBB21237:
.LBI21237:
.LBB21238:
.LBE21238:
.LBE21237:
.LBB21240:
.LBI21240:
.LBB21241:
.LBE21241:
.LBE21240:
.LBE21228:
.LBB21251:
.LBI21251:
.LBB21252:
.LBI21252:
.LBB21253:
.LBE21253:
.LBE21252:
.LBB21256:
.LBI21256:
.LBB21257:
.LBE21257:
.LBE21256:
.LBB21259:
.LBI21259:
.LBB21260:
.LBE21260:
.LBE21259:
.LBB21262:
.LBI21262:
.LBB21263:
.LBE21263:
.LBE21262:
.LBE21251:
.LBB21270:
.LBI21270:
.LBB21271:
.LBI21271:
.LBB21272:
.LBE21272:
.LBE21271:
.LBB21275:
.LBI21275:
.LBB21276:
.LBE21276:
.LBE21275:
.LBB21278:
.LBI21278:
.LBB21279:
.LBE21279:
.LBE21278:
.LBB21281:
.LBI21281:
.LBB21282:
.LBE21282:
.LBE21281:
.LBE21270:
.LBB21289:
.LBI21289:
.LBB21290:
.LBE21290:
.LBE21289:
.LBB21294:
.LBB21244:
.LBB21231:
	mvn	r3, #0
.LBE21231:
.LBE21244:
.LBE21294:
.LBB21295:
.LBB21220:
.LBB21206:
	mov	r1, #16
.LBE21206:
.LBE21220:
.LBE21295:
.LBB21296:
.LBB21291:
	mov	r0, #223
.LBE21291:
.LBE21296:
.LBB21297:
.LBB21245:
.LBB21232:
	str	r3, [sp, #304]
.LBE21232:
.LBE21245:
.LBE21297:
.LBB21298:
.LBB21284:
.LBB21273:
	str	r3, [sp, #344]
.LBE21273:
.LBE21284:
.LBE21298:
.LBB21299:
.LBB21221:
.LBB21214:
	mov	r2, #4
.LBE21214:
.LBE21221:
.LBE21299:
.LBB21300:
.LBB21246:
.LBB21242:
	mov	r3, #2
.LBE21242:
.LBE21246:
.LBE21300:
.LBB21301:
.LBB21292:
	add	ip, sp, #352
.LVL10197:
.LBE21292:
.LBE21301:
.LBB21302:
.LBB21222:
.LBB21207:
	str	r6, [sp, #288]
.LBE21207:
.LBE21222:
.LBE21302:
.LBB21303:
.LBB21247:
.LBB21233:
	str	r6, [sp, #296]
.LBE21233:
.LBE21247:
.LBB21248:
.LBB21239:
	str	r4, [sp, #300]
.LBE21239:
.LBE21248:
.LBE21303:
.LBB21304:
.LBB21285:
.LBB21280:
	str	r4, [sp, #340]
.LBE21280:
.LBE21285:
.LBE21304:
.LBB21305:
.LBB21265:
.LBB21254:
	str	r6, [sp, #328]
.LBE21254:
.LBE21265:
.LBE21305:
.LBB21306:
.LBB21286:
.LBB21274:
	str	r6, [sp, #336]
.LBE21274:
.LBE21286:
.LBE21306:
.LBB21307:
.LBB21293:
	strh	r0, [ip]	@ movhi
.LVL10198:
.LBE21293:
.LBE21307:
.LBB21308:
.LBI21308:
.LBB21309:
.LBE21309:
.LBE21308:
.LBB21311:
.LBB21223:
.LBB21208:
	str	r1, [sp, #276]
.LBE21208:
.LBE21223:
.LBE21311:
.LBB21312:
.LBB21266:
.LBB21255:
	str	r1, [sp, #316]
.LBE21255:
.LBE21266:
.LBE21312:
.LBB21313:
.LBB21314:
	add	r1, sp, #380
.LBE21314:
.LBE21313:
.LBB21317:
.LBB21224:
.LBB21215:
	str	r2, [sp, #280]
.LBE21215:
.LBE21224:
.LBE21317:
.LBB21318:
.LBB21249:
.LBB21243:
	str	r3, [sp, #308]
.LBE21243:
.LBE21249:
.LBE21318:
.LBB21319:
.LBB21267:
.LBB21261:
	str	r2, [sp, #320]
.LBE21261:
.LBE21267:
.LBE21319:
.LBB21320:
.LBB21315:
	strh	r2, [r1]	@ movhi
.LBE21315:
.LBE21320:
.LBB21321:
.LBB21322:
	add	r2, sp, #368
.LBE21322:
.LBE21321:
.LBB21325:
.LBB21287:
.LBB21283:
	str	r3, [sp, #348]
.LBE21283:
.LBE21287:
.LBE21325:
.LBB21326:
.LBB21323:
	strh	r3, [r2]	@ movhi
.LBE21323:
.LBE21326:
.LBB21327:
.LBB21310:
	mov	r3, #1
	add	r2, sp, #360
	strh	r3, [r2]	@ movhi
.LVL10199:
.LBE21310:
.LBE21327:
.LBB21328:
.LBI21321:
.LBB21324:
.LBE21324:
.LBE21328:
.LBB21329:
.LBI21329:
.LBB21330:
.LBE21330:
.LBE21329:
.LBB21333:
.LBB21225:
.LBB21218:
	ldr	r3, .L10280+72
.LBE21218:
.LBE21225:
.LBE21333:
.LBB21334:
.LBB21331:
	add	r2, sp, #372
.LVL10200:
.LBE21331:
.LBE21334:
.LBB21335:
.LBB21226:
.LBB21219:
	str	r3, [sp, #284]
.LBE21219:
.LBE21226:
.LBE21335:
.LBB21336:
.LBB21268:
.LBB21264:
	str	r3, [sp, #324]
.LBE21264:
.LBE21268:
.LBE21336:
.LBB21337:
.LBB21250:
.LBB21236:
	ldr	r3, .L10280+68
	str	r3, [sp, #292]
.LBE21236:
.LBE21250:
.LBE21337:
.LBB21338:
.LBB21288:
.LBB21277:
	str	r3, [sp, #332]
.LBE21277:
.LBE21288:
.LBE21338:
.LBB21339:
.LBB21227:
.LBB21211:
	ldr	r3, .L10280+52
	str	r3, [sp, #272]
.LBE21211:
.LBE21227:
.LBE21339:
.LBB21340:
.LBB21269:
.LBB21258:
	add	r3, r3, #32
	str	r3, [sp, #312]
.LBE21258:
.LBE21269:
.LBE21340:
.LBB21341:
.LBB21332:
	ldr	r3, .L10280+56
	strh	r3, [r2]	@ movhi
.LVL10201:
.LBE21332:
.LBE21341:
.LBB21342:
.LBI21313:
.LBB21316:
.L9967:
.LBE21316:
.LBE21342:
	ldr	r5, [sp, #100]
.LBB21343:
.LBB21344:
.LBB21345:
.LBB21346:
	mov	r4, #1
.LBE21346:
.LBE21345:
.LBE21344:
.LBE21343:
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL10202:
	mov	r3, r5
	vldr.32	s13, [r5, #656]
	vldr.32	s14, [r5, #660]
	vldr.32	s15, [r5, #664]
	vldr.32	s11, [r5, #668]
.LVL10203:
	vldr.32	s12, [r5, #672]
	ldr	lr, [r3, #684]	@ float
	add	r3, r3, #540
	ldrsb	r2, [r3]
.LVL10204:
.LBB21358:
.LBI21343:
.LBB21353:
.LBB21350:
.LBI21345:
.LBB21347:
.LBE21347:
.LBE21350:
	ldr	r1, .L10280+128
.LBE21353:
.LBE21358:
	ldrsb	r3, [r3, #1]
.LBB21359:
.LBB21354:
.LBB21351:
.LBB21348:
	ldr	ip, .L10280+124
.LBE21348:
.LBE21351:
.LBE21354:
.LBE21359:
	ldr	r6, [r5, #676]	@ float
	ldr	r5, [r5, #680]	@ float
.LBB21360:
.LBB21355:
.LBB21352:
.LBB21349:
	strb	r4, [ip, r2]
.LVL10205:
.LBE21349:
.LBE21352:
.LBE21355:
.LBE21360:
	mov	r0, #0
.LBB21361:
.LBB21356:
	add	r2, r1, r2, lsl #4
.LVL10206:
.LBE21356:
.LBE21361:
.LBB21362:
.LBB21363:
.LBB21364:
.LBB21365:
	strb	r4, [ip, r3]
.LBE21365:
.LBE21364:
	add	r3, r1, r3, lsl #4
.LBE21363:
.LBE21362:
	ldr	r1, [sp, #72]
.LBB21369:
.LBB21357:
	vstr.32	s13, [r2, #12]
	vstr.32	s14, [r2, #8]
	vstr.32	s15, [r2, #4]
	vstr.32	s11, [r2]
.LVL10207:
.LBE21357:
.LBE21369:
.LBB21370:
.LBI21362:
.LBB21368:
.LBB21367:
.LBI21364:
.LBB21366:
.LBE21366:
.LBE21367:
	vstr.32	s12, [r3, #12]
	str	r6, [r3, #8]	@ float
	str	r5, [r3, #4]	@ float
	str	lr, [r3]	@ float
.LVL10208:
.LBE21368:
.LBE21370:
	bl	C3D_TexBind
.LVL10209:
	ldr	r3, [sp, #68]
	mov	r0, r4
	cmp	r3, #2
	beq	.L10267
	ldr	r4, [sp, #72]
	mov	r1, r4
	bl	C3D_TexBind
.LVL10210:
	mov	r1, r4
	mov	r0, #2
	bl	C3D_TexBind
.LVL10211:
.L9969:
.LBB21371:
	mov	r4, #0
.LVL10212:
.L9970:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10213:
	mov	lr, r8
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10214:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r8, r8, #20
	str	r3, [ip]
.LVL10215:
	bne	.L9970
.LBE21371:
	ldr	r3, [sp, #68]
	cmp	r3, #2
	beq	.L9971
	mov	r1, #2
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10216:
	mov	r0, r10
	ldr	r1, [fp, #3608]
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10217:
	add	r3, r10, #20480
	mov	r0, #3
	ldrb	r1, [r3, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10218:
.L9972:
.LBB21372:
	mov	r4, #0
.LVL10219:
.L9973:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10220:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10221:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10222:
	bne	.L9973
.LVL10223:
.L10242:
.LBE21372:
.LBE21453:
.LBE21865:
.LBB21866:
.LBB21628:
.LBB21458:
	mov	r4, #0
	ldr	r3, .L10280+60
.LBE21458:
	ldr	r0, [fp, #3768]
.LBB21459:
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10224:
	str	r4, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10225:
.LBE21459:
	bl	C3D_BindProgram
.LVL10226:
	strb	r4, [r9, #3209]
.LVL10227:
	b	.L9963
.L10252:
.LBE21628:
.LBE21866:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	mov	r0, r10
	cmp	r3, #26
	ldr	r1, [sp, #64]
	beq	.L10268
.LVL10228:
	cmp	r3, #27
	beq	.L10269
	bl	drawProphecyBatch
.LVL10229:
	b	.L9963
.LVL10230:
.L10266:
.LBB21867:
.LBB21454:
.LBB21373:
.LBI21373:
.LBB21374:
.LBI21374:
.LBB21375:
.LBE21375:
.LBE21374:
.LBB21378:
.LBI21378:
.LBB21379:
.LBE21379:
.LBE21378:
.LBB21382:
.LBI21382:
.LBB21383:
.LBE21383:
.LBE21382:
.LBB21385:
.LBI21385:
.LBB21386:
.LBE21386:
.LBE21385:
.LBE21373:
.LBB21396:
.LBI21396:
.LBB21397:
.LBI21397:
.LBB21398:
.LBE21398:
.LBE21397:
.LBB21401:
.LBI21401:
.LBB21402:
.LBE21402:
.LBE21401:
.LBB21405:
.LBI21405:
.LBB21406:
.LBE21406:
.LBE21405:
.LBB21408:
.LBI21408:
.LBB21409:
.LBE21409:
.LBE21408:
.LBB21412:
.LBB21399:
	mvn	r3, #0
	str	r3, [sp, #304]
.LBE21399:
.LBE21412:
.LBB21413:
.LBB21410:
	ldr	r3, [sp, #68]
.LBE21410:
.LBE21413:
.LBE21396:
.LBB21419:
.LBB21420:
	add	r2, sp, #328
.LBE21420:
.LBE21419:
.LBB21423:
.LBB21414:
.LBB21407:
	str	r4, [sp, #300]
.LBE21407:
.LBE21414:
.LBB21415:
.LBB21411:
	str	r3, [sp, #308]
.LVL10231:
.LBE21411:
.LBE21415:
.LBE21423:
.LBB21424:
.LBI21419:
.LBB21421:
.LBE21421:
.LBE21424:
.LBB21425:
.LBB21389:
.LBB21376:
	str	r6, [sp, #288]
.LBE21376:
.LBE21389:
.LBE21425:
.LBB21426:
.LBB21416:
.LBB21400:
	str	r6, [sp, #296]
.LBE21400:
.LBE21416:
.LBE21426:
.LBB21427:
.LBB21422:
	strh	r3, [r2]	@ movhi
.LVL10232:
.LBE21422:
.LBE21427:
.LBB21428:
.LBI21428:
.LBB21429:
.LBE21429:
.LBE21428:
.LBB21431:
.LBB21390:
.LBB21384:
	mov	r3, #4
	str	r3, [sp, #280]
.LBE21384:
.LBE21390:
.LBB21391:
.LBB21377:
	mov	r3, #16
	str	r3, [sp, #276]
.LBE21377:
.LBE21391:
.LBE21431:
.LBB21432:
.LBB21430:
	mov	r3, #3
	add	r2, sp, #332
.LVL10233:
	strh	r3, [r2]	@ movhi
.LVL10234:
.LBE21430:
.LBE21432:
.LBB21433:
.LBI21433:
.LBB21434:
.LBE21434:
.LBE21433:
.LBB21437:
.LBB21438:
	mov	r3, #1
	add	r2, sp, #348
.LVL10235:
	strh	r3, [r2, #2]	@ movhi
.LBE21438:
.LBE21437:
.LBB21441:
.LBB21435:
	ldr	r3, [sp, #336]
.LBE21435:
.LBE21441:
	ldr	r4, [sp, #100]
.LVL10236:
.LBB21442:
.LBB21436:
	bic	r3, r3, #16711680
	bic	r3, r3, #53248
	orr	r3, r3, #8192
	str	r3, [sp, #336]
.LVL10237:
.LBE21436:
.LBE21442:
.LBB21443:
.LBI21437:
.LBB21439:
.LBE21439:
.LBE21443:
.LBB21444:
.LBB21392:
.LBB21380:
	ldr	r3, .L10280+64
.LBE21380:
.LBE21392:
.LBE21444:
	ldr	ip, [sp, #72]
.LBB21445:
.LBB21393:
.LBB21381:
	str	r3, [sp, #272]
.LBE21381:
.LBE21393:
.LBE21445:
.LBB21446:
.LBB21417:
.LBB21403:
	ldr	r3, .L10280+68
.LBE21403:
.LBE21417:
.LBE21446:
	add	lr, r4, #632
.LBB21447:
.LBB21418:
.LBB21404:
	str	r3, [sp, #292]
.LBE21404:
.LBE21418:
.LBE21447:
.LBB21448:
.LBB21394:
.LBB21387:
	ldr	r3, .L10280+72
.LBE21387:
.LBE21394:
.LBE21448:
.LBB21449:
.LBB21440:
	add	r2, r2, #2
.LBE21440:
.LBE21449:
.LBB21450:
.LBB21395:
.LBB21388:
	str	r3, [sp, #284]
.LBE21388:
.LBE21395:
.LBE21450:
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
.LVL10238:
	ldm	ip, {r0, r1}
	stm	lr, {r0, r1}
.LVL10239:
.LBB21451:
.LBI21451:
.LBB21452:
	ldr	r3, [r4, #644]
	orr	r3, r3, #6
	str	r3, [r4, #644]
.LVL10240:
	b	.L9967
.LVL10241:
.L10071:
.LBE21452:
.LBE21451:
.LBE21454:
.LBE21867:
.LBB21868:
.LBB21859:
.LBB21854:
.LBB21849:
.LBB21842:
.LBB21835:
.LBB21830:
.LBB21814:
.LBB21812:
.LBB21810:
	ldr	r3, .L10280+88
.LVL10242:
.L9930:
	ldrb	ip, [r5, #41]	@ zero_extendqisi2
	ldr	lr, .L10280+140
	cmp	ip, #0
	ldr	r1, .L10280+76
	movne	r1, lr
	ldr	ip, [r5, #24]
	str	r0, [sp, #4]
	str	r2, [sp]
	str	r1, [sp, #8]
	mov	r0, r6
.LVL10243:
	mov	r1, #160
	ldr	r2, .L10280+80
.LVL10244:
	str	ip, [sp, #12]
	bl	snprintf
.LVL10245:
	ldr	fp, [r5, #56]
.LVL10246:
.L9933:
.LBE21810:
.LBE21812:
.LBE21814:
.LBE21830:
.LBE21835:
.LBE21842:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10247:
	mov	r5, r0
.LVL10248:
	mov	r2, #40
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10249:
	bl	memset
.LVL10250:
	cmp	fp, #0
	cmpne	r5, fp
	bne	.L10270
.LVL10251:
.L9926:
	ldr	r3, [sp, #68]
	str	r5, [sp, #56]
	str	r3, [sp, #60]
	ldrh	r3, [r4, #8]
	ldr	r0, .L10280+84
	str	r3, [sp, #52]
	ldrh	r3, [r4, #10]
	str	r3, [sp, #48]
	ldrb	r3, [r4, #4]	@ zero_extendqisi2
	and	r3, r3, #15
	str	r3, [sp, #44]
	ldr	r3, [r4]
	vstr.64	d8, [sp, #24]
	vstr.64	d11, [sp, #16]
	vstr.64	d9, [sp, #8]
	vstr.64	d10, [sp]
	str	r3, [sp, #40]
	str	r7, [sp, #32]
	str	r6, [sp, #36]
	ldr	r3, [sp, #64]
	ldr	r2, [r9, #3512]
	ldr	r1, [r8, #348]
	bl	logInfo
.LVL10252:
.LBE21849:
	ldr	r3, [sp, #76]
	add	r7, r7, #1
.LVL10253:
	cmp	r7, r3
	bne	.L9951
	ldr	fp, [sp, #88]
	b	.L9916
.LVL10254:
.L9929:
.LBB21850:
.LBB21843:
.LBB21836:
.LBB21831:
.LBB21815:
.LBB21813:
.LBB21811:
	ldr	ip, .L10280+88
	cmp	r4, r1
	ldr	r3, .L10280+92
.LVL10255:
	moveq	r3, ip
	b	.L9930
.LVL10256:
.L9923:
.LBE21811:
.LBE21813:
.LBE21815:
.LBE21831:
	ldr	r3, .L10280+96
.LBE21836:
.LBE21843:
	mov	r2, #40
.LBB21844:
.LBB21837:
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
.LVL10257:
.LBE21837:
.LBE21844:
	ldr	r0, [sp, #68]
	mov	r1, #0
	bl	memset
.LVL10258:
	mov	r5, #0
	b	.L9926
.LVL10259:
.L10270:
	mov	r3, fp
	mov	r1, #40
	ldr	r2, .L10280+100
	ldr	r0, [sp, #68]
	bl	snprintf
.LVL10260:
	b	.L9926
.LVL10261:
.L10249:
.LBE21850:
.LBE21854:
.LBE21859:
.LBE21868:
.LBB21869:
.LBB21180:
.LBB21172:
	mov	r0, #1
	ldr	r2, [r5]
	strb	r0, [r3, #-1104]
	ldr	r1, [r4]
	ldr	r0, .L10280+104
	bl	logWarn
.LVL10262:
	b	.L9962
.L10248:
.LBE21172:
	mov	r0, #16384
	bl	CtrGpu_canWrapCommandBuffer
.LVL10263:
	cmp	r0, #0
	beq	.L9958
	mov	r0, r10
	bl	flushVertexCache
.LVL10264:
.LBB21173:
.LBI21173:
.LBB21174:
	mov	r3, #0
	str	r3, [r9, #3544]
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9959
	mov	r1, #1
	mov	r0, r10
	bl	reserveGxCommands.part.0.constprop.0
.LVL10265:
.L9959:
.LBE21174:
.LBE21173:
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	bls	.L9953
	mov	r0, #0
	bl	C3D_FrameSplit
.LVL10266:
	bl	CtrGpu_wrapCommandBuffer
.LVL10267:
	mov	r1, #0
	ldr	r2, [sp, #100]
	ldr	r3, [r2, #792]
	add	r3, r3, #1
	str	r3, [r2, #792]
.LBB21175:
	ldr	r3, [r9, #3424]
.LBE21175:
	strb	r1, [r9, #3540]
.LBB21176:
	cmp	r3, r1
.LBE21176:
	strb	r1, [r9, #3552]
.LBB21177:
.LVL10268:
	beq	.L9960
	ldr	r2, [r9, #3420]
	add	r3, r3, r3, lsl #5
	add	r3, r2, r3, lsl #3
.LVL10269:
.L9961:
	strb	r1, [r2, #41]
	add	r2, r2, #264
	cmp	r3, r2
	bne	.L9961
.L9960:
.LBE21177:
.LVL10270:
.LBB21178:
.LBI21178:
.LBB21179:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9953
	mov	r0, r10
	bl	applyAllState
.LVL10271:
	b	.L9953
.LVL10272:
.L10251:
.LBE21179:
.LBE21178:
.LBE21180:
.LBE21869:
.LBB21870:
.LBI21456:
.LBB21629:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10273:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
	add	r0, r10, #15808
	lsrne	r3, r3, #5
.LVL10274:
.LBB21460:
.LBI21460:
.LBB21461:
.LBE21461:
.LBE21460:
	add	r0, r0, #56
.LBB21466:
.LBB21462:
	cmp	r1, r0
	moveq	r2, #0
	andne	r2, r3, #1
	add	r7, sp, #272
.LBE21462:
.LBE21466:
.LBB21467:
	mov	r5, #0
.LBE21467:
.LBB21480:
.LBB21481:
	mov	r4, r7
.LBE21481:
.LBE21480:
.LBB21483:
.LBB21463:
	ldr	lr, [r1, #12]
	rsb	r2, r2, #0
	bic	lr, lr, #6
	and	r2, r2, #6
.LBE21463:
.LBE21483:
	ldr	ip, [r8, #2324]
.LBB21484:
.LBB21464:
	orr	r2, r2, lr
.LBE21464:
.LBE21484:
	ldr	r0, [r8, #2328]
.LBB21485:
.LBB21465:
	str	r2, [r1, #12]
.LVL10275:
.LBE21465:
.LBE21485:
.LBB21486:
.LBI21486:
.LBB21487:
	ldr	r2, [ip, #12]
	rsb	r3, r3, #0
.LVL10276:
	and	r3, r3, #6
.LVL10277:
	bic	r2, r2, #6
	orr	r2, r2, r3
	str	r2, [ip, #12]
.LVL10278:
.LBE21487:
.LBE21486:
.LBB21488:
.LBI21480:
.LBB21482:
	ldr	r2, [r0, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r0, #12]
.LVL10279:
.LBE21482:
.LBE21488:
.LBB21489:
.LBB21468:
.LBB21469:
	str	r1, [sp, #72]
	str	r6, [sp, #76]
.LVL10280:
.L9977:
.LBE21469:
.LBE21468:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10281:
	mov	lr, r6
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21475:
.LBB21470:
	ldr	r2, .L10280+108
.LBE21470:
.LBE21475:
	str	r3, [lr]
.LBB21476:
.LBI21468:
.LBB21471:
	mov	r3, #0
.LBE21471:
.LBE21476:
	add	r4, r4, #20
.LBB21477:
.LBB21472:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21472:
.LBE21477:
	add	r5, r5, #1
.LVL10282:
	cmp	r5, #6
.LBB21478:
.LBB21473:
	strd	r2, [r4, #-8]
.LBE21473:
.LBE21478:
	add	r6, r6, #20
.LBB21479:
.LBB21474:
	str	r3, [r4, #-12]
.LBE21474:
.LBE21479:
.LVL10283:
	bne	.L9977
.LBE21489:
	ldrb	r2, [r8, #2320]	@ zero_extendqisi2
	ldrb	r3, [r8, #2396]	@ zero_extendqisi2
	cmp	r2, #1
	ldr	r1, [sp, #72]
	ldr	r6, [sp, #76]
	lsl	r3, r3, #24
.LVL10284:
	beq	.L10271
	cmp	r2, #4
	beq	.L10272
.LVL10285:
.LBB21490:
.LBI21490:
.LBB21491:
.LBE21491:
.LBE21490:
.LBB21493:
.LBB21494:
	mov	r2, #95
.LBE21494:
.LBE21493:
.LBB21497:
.LBB21498:
	str	r3, [sp, #344]
.LBE21498:
.LBE21497:
.LBB21500:
.LBB21501:
	mov	r3, #1
.LVL10286:
.LBE21501:
.LBE21500:
.LBB21504:
.LBB21495:
	add	r0, sp, #312
	strh	r2, [r0]	@ movhi
.LBE21495:
.LBE21504:
.LBB21505:
.LBB21502:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE21502:
.LBE21505:
.LBB21506:
.LBB21507:
	add	r2, sp, #340
	strh	r3, [r2]	@ movhi
.LBE21507:
.LBE21506:
.LBB21509:
.LBB21510:
	mov	r3, #239
	add	r2, sp, #332
	strh	r3, [r2]	@ movhi
.LBE21510:
.LBE21509:
.LBB21512:
.LBB21513:
	ldr	r3, [sp, #296]
.LBE21513:
.LBE21512:
.LBB21516:
.LBB21517:
	add	r0, sp, #316
.LBE21517:
.LBE21516:
.LBB21523:
.LBB21514:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #512
	str	r3, [sp, #296]
.LBE21514:
.LBE21523:
.LBB21524:
.LBB21518:
	add	r3, sp, #316
	ldrh	r2, [r3]
.LBE21518:
.LBE21524:
.LBB21525:
.LBB21526:
	add	r3, sp, #336
	ldrh	r3, [r3]
.LBE21526:
.LBE21525:
.LBB21531:
.LBB21519:
	bic	r2, r2, #4032
	bic	r2, r2, #15
.LBE21519:
.LBE21531:
.LBB21532:
.LBB21527:
	bic	r3, r3, #4048
.LBE21527:
.LBE21532:
.LBB21533:
.LBB21520:
	orr	r2, r2, #48
.LBE21520:
.LBE21533:
.LBB21534:
.LBB21528:
	bic	r3, r3, #15
.LBE21528:
.LBE21534:
.LBB21535:
.LBB21521:
	strh	r2, [r0]	@ movhi
.LBE21521:
.LBE21535:
.LBB21536:
.LBB21529:
	orr	r3, r3, #32
	add	r2, sp, #336
	strh	r3, [r2]	@ movhi
.LBE21529:
.LBE21536:
.LBB21537:
.LBB21492:
	ldr	r3, .L10280+112
	str	r3, [sp, #272]
.LVL10287:
.LBE21492:
.LBE21537:
.LBB21538:
.LBI21538:
.LBB21539:
	ldr	r3, .L10280+160
	str	r3, [sp, #280]
.LVL10288:
.LBE21539:
.LBE21538:
.LBB21540:
.LBI21540:
.LBB21541:
.LBE21541:
.LBE21540:
.LBB21543:
.LBI21512:
.LBB21515:
.LBE21515:
.LBE21543:
.LBB21544:
.LBI21544:
.LBB21545:
.LBE21545:
.LBE21544:
.LBB21547:
.LBB21542:
	ldr	r3, .L10280+116
	str	r3, [sp, #292]
.LBE21542:
.LBE21547:
.LBB21548:
.LBB21546:
	ldr	r3, .L10280+120
	str	r3, [sp, #300]
.LVL10289:
.LBE21546:
.LBE21548:
.LBB21549:
.LBI21493:
.LBB21496:
.LBE21496:
.LBE21549:
.LBB21550:
.LBI21516:
.LBB21522:
.LBE21522:
.LBE21550:
.LBB21551:
.LBI21500:
.LBB21503:
.LBE21503:
.LBE21551:
.LBB21552:
.LBI21509:
.LBB21511:
.LBE21511:
.LBE21552:
.LBB21553:
.LBI21525:
.LBB21530:
.LBE21530:
.LBE21553:
.LBB21554:
.LBI21506:
.LBB21508:
.LBE21508:
.LBE21554:
.LBB21555:
.LBI21497:
.LBB21499:
.L9979:
.LBE21499:
.LBE21555:
	ldr	r0, [r8, #2312]
	str	r1, [sp, #68]
	bl	C3D_BindProgram
.LVL10290:
.LBB21556:
.LBB21557:
.LBB21558:
.LBB21559:
.LBB21560:
.LBB21561:
	mov	lr, #1
.LBE21561:
.LBE21560:
.LBE21559:
.LBE21558:
	add	r0, r10, #22784
	ldrsb	r3, [r0, #12]
	ldr	ip, .L10280+124
	ldr	r2, .L10280+128
	ldr	r1, [sp, #68]
	add	ip, r3, ip
	add	r2, r2, r3, lsl #4
	add	r3, r0, #28
	add	r0, r0, #92
.LVL10291:
.L9981:
	vldr.32	s14, [r3]
	vldr.32	s15, [r3, #4]
	ldr	r5, [r3, #8]	@ float
	ldr	r4, [r3, #12]	@ float
.LVL10292:
.LBB21568:
.LBI21558:
.LBB21566:
.LBB21564:
.LBI21560:
.LBB21562:
.LBE21562:
.LBE21564:
.LBE21566:
.LBE21568:
.LBE21557:
	add	r3, r3, #16
.LVL10293:
	cmp	r3, r0
.LBB21570:
.LBB21569:
.LBB21567:
	vstr.32	s14, [r2, #12]
	vstr.32	s15, [r2, #8]
	str	r5, [r2, #4]	@ float
.LBB21565:
.LBB21563:
	strb	lr, [ip], #1
.LVL10294:
.LBE21563:
.LBE21565:
	str	r4, [r2], #16	@ float
.LVL10295:
.LBE21567:
.LBE21569:
.LBE21570:
	bne	.L9981
.LBE21556:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10296:
	mov	r0, #1
	ldr	r1, [r8, #2324]
	bl	C3D_TexBind
.LVL10297:
	mov	r0, #2
	ldr	r1, [r8, #2328]
	bl	C3D_TexBind
.LVL10298:
.LBB21571:
	mov	r4, #0
.LVL10299:
.L9982:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10300:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10301:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10302:
	bne	.L9982
.LBE21571:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9983
.LVL10303:
.LBB21572:
.LBI21572:
.LBB21573:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9983
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10273
.LVL10304:
.L9983:
.LBE21573:
.LBE21572:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10305:
.L9984:
.LBB21574:
	mov	r4, #0
.LVL10306:
.L9985:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10307:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10308:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10309:
	bne	.L9985
	b	.L10242
.LVL10310:
.L9971:
.LBE21574:
.LBE21629:
.LBE21870:
.LBB21871:
.LBB21455:
	mov	r5, #1
	mov	r2, r4
	mov	r4, #0
.LVL10311:
	mov	r3, #7
	mov	r1, r4
	mov	r0, r4
	strd	r4, [sp]
	bl	C3D_AlphaBlend
.LVL10312:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10313:
	mov	r2, r5
	mov	r3, r4
	mov	r1, r4
	mov	r0, r4
	str	r4, [sp, #4]
	str	r5, [sp]
	bl	C3D_AlphaBlend
.LVL10314:
	b	.L9972
.LVL10315:
.L10267:
	add	r1, r10, #29184
	add	r1, r1, #120
	bl	C3D_TexBind
.LVL10316:
	b	.L9969
.LVL10317:
.L10074:
.LBE21455:
.LBE21871:
.LBB21872:
.LBB21860:
.LBB21855:
.LBB21851:
.LBB21845:
.LBB21838:
.LBB21832:
.LBB21827:
.LBB21822:
	mov	r0, #120
	mov	fp, #0
.LVL10318:
.L9938:
	ldrb	r2, [r5, #22]	@ zero_extendqisi2
.LVL10319:
	add	r3, r5, fp
	ldrb	ip, [r3, #76]	@ zero_extendqisi2
	ldrb	lr, [r5, #20]	@ zero_extendqisi2
	ldr	r3, .L10280+140
	cmp	r2, #0
	ldr	r1, .L10280+144
	moveq	r1, r3
	cmp	lr, #0
	ldr	r2, .L10280+148
	moveq	r2, r3
	cmp	ip, #0
	ldr	lr, .L10280+152
	movne	lr, r3
	ldmib	r5, {r3, ip}
	str	lr, [sp, #84]
	ldr	lr, [r5, #84]
	str	lr, [sp, #36]
	ldrsh	lr, [r5, #14]
	str	lr, [sp, #32]
	ldrsh	lr, [r5, #12]
	str	lr, [sp, #28]
	ldrsh	lr, [r5, #18]
	str	lr, [sp, #24]
	ldrsh	lr, [r5, #16]
	str	r0, [sp, #4]
	str	lr, [sp, #20]
	ldr	lr, [sp, #84]
	str	r1, [sp, #8]
	str	r2, [sp, #12]
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L10280+156
	str	ip, [sp]
	str	lr, [sp, #16]
	add	r5, r5, fp, lsl #2
.LVL10320:
	bl	snprintf
.LVL10321:
	ldr	fp, [r5, #92]
.LVL10322:
	b	.L9933
.LVL10323:
.L10271:
.LBE21822:
.LBE21827:
.LBE21832:
.LBE21838:
.LBE21845:
.LBE21851:
.LBE21855:
.LBE21860:
.LBE21872:
.LBB21873:
.LBB21630:
.LBB21575:
.LBI21575:
.LBB21576:
.LBE21576:
.LBE21575:
.LBB21578:
.LBI21578:
.LBB21579:
.LBE21579:
.LBE21578:
.LBB21582:
.LBI21582:
.LBB21583:
.LBE21583:
.LBE21582:
.LBB21585:
.LBB21586:
	str	r3, [sp, #304]
.LBE21586:
.LBE21585:
.LBB21588:
.LBB21580:
	ldr	r3, [sp, #276]
.LVL10324:
.LBE21580:
.LBE21588:
.LBB21589:
.LBB21590:
	add	r2, sp, #296
.LBE21590:
.LBE21589:
.LBB21593:
.LBB21581:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #276]
.LBE21581:
.LBE21593:
.LBB21594:
.LBB21591:
	add	r3, sp, #296
	ldrh	r3, [r3]
	bic	r3, r3, #4048
	bic	r3, r3, #15
	orr	r3, r3, #32
	strh	r3, [r2]	@ movhi
.LBE21591:
.LBE21594:
.LBB21595:
.LBB21584:
	ldr	r3, .L10280+160
	str	r3, [sp, #280]
.LVL10325:
.LBE21584:
.LBE21595:
.LBB21596:
.LBI21596:
.LBB21597:
.LBE21597:
.LBE21596:
.LBB21599:
.LBB21600:
	str	r3, [sp, #300]
.LBE21600:
.LBE21599:
.LBB21602:
.LBB21577:
	ldr	r3, .L10280+164
	str	r3, [sp, #272]
.LBE21577:
.LBE21602:
.LBB21603:
.LBB21598:
	ldr	r3, .L10280+168
	str	r3, [sp, #292]
.LVL10326:
.LBE21598:
.LBE21603:
.LBB21604:
.LBI21589:
.LBB21592:
.LBE21592:
.LBE21604:
.LBB21605:
.LBI21599:
.LBB21601:
.LBE21601:
.LBE21605:
.LBB21606:
.LBI21585:
.LBB21587:
	b	.L9979
.LVL10327:
.L10253:
.LBE21587:
.LBE21606:
.LBE21630:
.LBE21873:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawShoujoBatch
.LVL10328:
	b	.L9963
.L10254:
.LVL10329:
.LBB21874:
.LBI21874:
.LBB21875:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r6, [fp, #3644]
.LVL10330:
	cmp	r3, #0
	beq	.L9991
.LVL10331:
	cmp	r3, #2
	bne	.L9993
.LVL10332:
.L9992:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r6, r3
	movne	r3, #6
	moveq	r3, #0
.L9994:
.LVL10333:
.LBB21876:
.LBI21876:
.LBB21877:
.LBE21877:
.LBE21876:
.LBB21879:
	mov	r5, #0
	add	r2, sp, #272
.LBE21879:
.LBB21888:
.LBB21878:
	mov	r4, r2
	str	r2, [sp, #72]
	ldr	r2, [r6, #12]
	add	r7, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r7, [sp, #68]
	str	r3, [r6, #12]
.LVL10334:
.LBE21878:
.LBE21888:
.LBB21889:
.L9995:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10335:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21880:
.LBB21881:
	ldr	r2, .L10282+4
.LBE21881:
.LBE21880:
	str	r3, [lr]
.LBB21885:
.LBI21880:
.LBB21882:
	mov	r3, #0
.LBE21882:
.LBE21885:
	add	r4, r4, #20
.LBB21886:
.LBB21883:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21883:
.LBE21886:
	add	r5, r5, #1
.LVL10336:
	cmp	r5, #6
.LBB21887:
.LBB21884:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE21884:
.LBE21887:
.LVL10337:
	bne	.L9995
.LBE21889:
.LVL10338:
.LBB21890:
.LBI21890:
.LBB21891:
.LBE21891:
.LBE21890:
.LBB21894:
.LBB21892:
	ldr	r3, .L10282+8
.LBE21892:
.LBE21894:
	ldr	r0, [r8, #2312]
.LBB21895:
.LBB21893:
	str	r3, [sp, #272]
.LVL10339:
.LBE21893:
.LBE21895:
.LBB21896:
.LBI21896:
.LBB21897:
	ldr	r3, .L10282+12
	str	r3, [sp, #280]
.LVL10340:
.LBE21897:
.LBE21896:
	bl	C3D_BindProgram
.LVL10341:
.LBB21898:
	mov	ip, #0
.LBB21899:
.LBB21900:
.LBB21901:
.LBB21902:
.LBB21903:
	mov	lr, #1
.LBE21903:
.LBE21902:
.LBE21901:
.LBE21900:
	add	r3, r10, #22784
	ldrsb	r3, [r3, #12]
	ldr	r0, .L10282+16
	ldr	r2, .L10282+20
	add	r0, r3, r0
	add	r2, r2, r3, lsl #4
.LVL10342:
.L9996:
	and	r3, ip, #1
	add	r3, r10, r3, lsl #4
	add	r3, r3, #22528
	ldr	r5, [r3, #116]	@ float
	ldr	r4, [r3, #120]	@ float
	ldr	r1, [r3, #124]	@ float
.LBE21899:
	add	ip, ip, #1
.LVL10343:
.LBB21910:
	ldr	r3, [r3, #128]	@ float
.LBE21910:
	cmp	ip, #4
.LBB21911:
.LVL10344:
.LBB21909:
.LBI21900:
.LBB21908:
.LBB21906:
.LBI21902:
.LBB21904:
.LBE21904:
.LBE21906:
	str	r5, [r2, #12]	@ float
	str	r4, [r2, #8]	@ float
	str	r1, [r2, #4]	@ float
.LBB21907:
.LBB21905:
	strb	lr, [r0], #1
.LVL10345:
.LBE21905:
.LBE21907:
	str	r3, [r2], #16	@ float
.LVL10346:
.LBE21908:
.LBE21909:
.LBE21911:
	bne	.L9996
.LBE21898:
.LBB21912:
	mov	r4, #0
.LBE21912:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10347:
	mov	r1, r6
	mov	r0, #1
	bl	C3D_TexBind
.LVL10348:
.LBB21913:
	ldr	r5, [sp, #72]
.LVL10349:
.L9997:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10350:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10351:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10352:
	bne	.L9997
.LBE21913:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9998
.LVL10353:
.LBB21914:
.LBI21914:
.LBB21915:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9998
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10274
.LVL10354:
.L9998:
.LBE21915:
.LBE21914:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10355:
.L9999:
.LBB21916:
	mov	r4, #0
.LVL10356:
.L10000:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10357:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10358:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10359:
	bne	.L10000
	b	.L10243
.LVL10360:
.L9991:
.LBE21916:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9992
.LVL10361:
.L9993:
.LBE21875:
.LBE21874:
.LBB21920:
.LBB21631:
.LBB21607:
	mov	r3, #0
	b	.L9994
.LVL10362:
.L10256:
.LBE21607:
.LBE21631:
.LBE21920:
.LBB21921:
.LBI21921:
.LBB21922:
.LBB21923:
	mov	r7, r4
	add	r2, sp, #272
.LBE21923:
	mov	r4, r2
.LBB21932:
.LBB21924:
.LBB21925:
	mov	r5, r7
	add	r3, sp, #152
.LBE21925:
.LBE21924:
.LBE21932:
	ldr	r6, [fp, #3644]
.LVL10363:
.LBB21933:
	str	r3, [sp, #76]
	str	r2, [sp, #72]
.LBE21933:
	str	r3, [sp, #68]
.LVL10364:
.L10012:
.LBB21934:
	mov	r0, r7
	bl	C3D_GetTexEnv
.LVL10365:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r4, r4, #20
	str	r3, [lr]
.LBB21929:
.LBI21924:
.LBB21926:
	ldr	r3, .L10282+4
.LBE21926:
.LBE21929:
	add	r7, r7, #1
.LVL10366:
.LBB21930:
.LBB21927:
	str	r3, [r4, #-20]
	mvn	r3, #0
.LBE21927:
.LBE21930:
	cmp	r7, #6
.LBB21931:
.LBB21928:
	stmdb	r4, {r3, r5}
	str	r5, [r4, #-16]
	str	r5, [r4, #-12]
.LBE21928:
.LBE21931:
.LVL10367:
	bne	.L10012
.LBE21934:
	ldrb	r7, [r8, #2401]	@ zero_extendqisi2
.LVL10368:
	cmp	r7, #1
	beq	.L10275
	cmp	r7, #2
	str	r5, [sp]
	beq	.L10276
.LVL10369:
.LBB21935:
.LBI21935:
.LBB21936:
.LBE21936:
.LBE21935:
.LBB21939:
.LBI21939:
.LBB21940:
	mov	r4, #1
.LBE21940:
.LBE21939:
	mov	r1, #0
.LBB21943:
.LBB21937:
	ldr	r3, .L10282+24
.LBE21937:
.LBE21943:
.LBB21944:
.LBB21941:
	add	r0, sp, #280
.LBE21941:
.LBE21944:
	mov	r2, #4
.LBB21945:
.LBB21938:
	str	r3, [sp, #272]
.LBE21938:
.LBE21945:
	str	r4, [sp, #4]
	mov	r3, #2
.LBB21946:
.LBB21942:
	strh	r4, [r0]	@ movhi
.LVL10370:
.LBE21942:
.LBE21946:
	mov	r0, r1
	bl	C3D_AlphaBlend
.LVL10371:
	ldr	r6, [sp, #100]
.LVL10372:
	add	r5, r10, #22784
	ldr	r0, [r6, #536]
	bl	C3D_BindProgram
.LVL10373:
.LBB21947:
.LBB21948:
	mov	r1, #1065353216
	mov	r2, #0
.LBE21948:
.LBE21947:
	add	ip, r6, #540
	ldrsb	ip, [ip]
.LVL10374:
.LBB21958:
.LBI21947:
.LBB21955:
.LBB21949:
.LBI21949:
.LBB21950:
.LBE21950:
.LBE21949:
	ldr	r3, .L10282+20
.LBB21953:
.LBB21951:
	ldr	lr, .L10282+16
.LBE21951:
.LBE21953:
	add	r3, r3, ip, lsl #4
.LBE21955:
.LBE21958:
	mov	r0, #0
.LBB21959:
.LBB21956:
	str	r1, [r3, #12]	@ float
	str	r1, [r3, #8]	@ float
.LBE21956:
.LBE21959:
	add	r1, r5, #112
.LBB21960:
.LBB21957:
.LBB21954:
.LBB21952:
	strb	r4, [lr, ip]
.LVL10375:
.LBE21952:
.LBE21954:
	str	r2, [r3, #4]	@ float
	str	r2, [r3]	@ float
.LVL10376:
.LBE21957:
.LBE21960:
	bl	C3D_TexBind
.LVL10377:
	mov	r0, r4
	add	r1, r5, #136
	bl	C3D_TexBind
.LVL10378:
.L10016:
.LBB21961:
	mov	r4, #0
	ldr	r5, [sp, #72]
.LVL10379:
.L10018:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10380:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10381:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10382:
	bne	.L10018
.LBE21961:
.LBB21962:
	mov	r4, #0
.LVL10383:
.LBE21962:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10384:
.LBB21963:
	ldr	r5, [sp, #76]
.LVL10385:
.L10019:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10386:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10387:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10388:
	bne	.L10019
.LBE21963:
	cmp	r7, #2
	beq	.L10020
.LVL10389:
.LBB21964:
	mov	r1, #0
	ldr	r3, .L10282+28
.LBE21964:
	ldr	r0, [fp, #3768]
.LBB21965:
	str	r1, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10390:
	str	r1, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10391:
.LBE21965:
	bl	C3D_BindProgram
.LVL10392:
.L10020:
	ldrb	r3, [r8, #2401]	@ zero_extendqisi2
	cmp	r3, #1
	beq	.L10021
	mov	r0, r10
	bl	applyBlend
.LVL10393:
.L10021:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L9963
.L10255:
.LBE21922:
.LBE21921:
.LVL10394:
.LBB22048:
.LBI22048:
.LBB22049:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10395:
	cmp	r3, #0
	beq	.L10002
.LVL10396:
	cmp	r3, #2
	bne	.L10004
.LVL10397:
.L10003:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r1, r3
	movne	r3, #6
	moveq	r3, #0
.L10005:
.LVL10398:
.LBB22050:
.LBI22050:
.LBB22051:
	add	r7, sp, #272
.LBE22051:
.LBE22050:
.LBB22053:
	mov	r5, #0
.LBE22053:
.LBB22062:
.LBB22052:
	mov	r4, r7
	ldr	r2, [r1, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r1, #12]
.LVL10399:
.LBE22052:
.LBE22062:
.LBB22063:
.L10006:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10400:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB22054:
.LBB22055:
	ldr	r2, .L10282+4
.LBE22055:
.LBE22054:
	str	r3, [lr]
.LBB22059:
.LBI22054:
.LBB22056:
	mov	r3, #0
.LBE22056:
.LBE22059:
	add	r4, r4, #20
.LBB22060:
.LBB22057:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE22057:
.LBE22060:
	add	r5, r5, #1
.LVL10401:
	cmp	r5, #6
.LBB22061:
.LBB22058:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE22058:
.LBE22061:
.LVL10402:
	bne	.L10006
.LBE22063:
.LVL10403:
.LBB22064:
.LBI22064:
.LBB22065:
.LBE22065:
.LBE22064:
.LBB22067:
.LBI22067:
.LBB22068:
.LBE22068:
.LBE22067:
.LBB22070:
.LBI22070:
.LBB22071:
.LBE22071:
.LBE22070:
.LBB22074:
.LBB22075:
	mov	r1, #62
.LBE22075:
.LBE22074:
.LBB22078:
.LBB22072:
	mov	r3, #2
.LBE22072:
.LBE22078:
.LBB22079:
.LBB22080:
	mov	r2, #253
.LBE22080:
.LBE22079:
.LBB22083:
.LBB22076:
	add	r0, sp, #292
	strh	r1, [r0]	@ movhi
.LBE22076:
.LBE22083:
.LBB22084:
.LBB22073:
	add	r1, sp, #288
	strh	r3, [r1]	@ movhi
.LVL10404:
.LBE22073:
.LBE22084:
.LBB22085:
.LBB22086:
	add	r1, sp, #308
	strh	r3, [r1]	@ movhi
.LBE22086:
.LBE22085:
.LBB22088:
.LBB22081:
	add	r1, sp, #312
	strh	r2, [r1]	@ movhi
.LBE22081:
.LBE22088:
.LBB22089:
.LBB22090:
	add	r1, sp, #372
	strh	r2, [r1, #2]	@ movhi
.LBE22090:
.LBE22089:
.LBB22093:
.LBB22094:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE22094:
.LBE22093:
.LBB22096:
.LBB22097:
	add	r2, sp, #328
	strh	r3, [r2]	@ movhi
.LBE22097:
.LBE22096:
.LBB22099:
.LBB22100:
	mov	r3, #5
	add	r2, sp, #300
	strh	r3, [r2]	@ movhi
.LBE22100:
.LBE22099:
.LBB22102:
.LBB22103:
	ldr	r3, [sp, #336]
.LBE22103:
.LBE22102:
.LBB22106:
	mov	r4, #0
.LBE22106:
.LBB22107:
.LBB22104:
	bic	r3, r3, #16449536
	bic	r3, r3, #53248
	orr	r3, r3, #270336
	str	r3, [sp, #336]
.LBE22104:
.LBE22107:
.LBB22108:
.LBB22109:
	ldr	r3, [sp, #376]
.LBE22109:
.LBE22108:
.LBB22112:
.LBB22091:
	add	r1, r1, #2
.LBE22091:
.LBE22112:
.LBB22113:
.LBB22110:
	bic	r3, r3, #16646144
	bic	r3, r3, #61440
	orr	r3, r3, #65536
	str	r3, [sp, #376]
.LBE22110:
.LBE22113:
.LBB22114:
.LBB22115:
	ldr	r3, [sp, #356]
	and	r3, r3, #-16777216
	orr	r3, r3, #25088
	str	r3, [sp, #356]
.LBE22115:
.LBE22114:
.LBB22117:
.LBB22118:
	ldr	r3, .L10282+32
	str	r3, [sp, #340]
.LBE22118:
.LBE22117:
.LBB22120:
.LBB22121:
	str	r3, [sp, #348]
.LBE22121:
.LBE22120:
.LBB22123:
.LBB22066:
	ldr	r3, .L10282+36
	str	r3, [sp, #272]
.LVL10405:
.LBE22066:
.LBE22123:
.LBB22124:
.LBB22069:
	ldr	r3, .L10282+40
	str	r3, [sp, #280]
.LVL10406:
.LBE22069:
.LBE22124:
.LBB22125:
.LBI22125:
.LBB22126:
	ldr	r3, [r8, #2284]
	str	r3, [sp, #284]
.LVL10407:
.LBE22126:
.LBE22125:
.LBB22127:
.LBI22074:
.LBB22077:
.LBE22077:
.LBE22127:
.LBB22128:
.LBI22099:
.LBB22101:
.LBE22101:
.LBE22128:
.LBB22129:
.LBI22085:
.LBB22087:
.LBE22087:
.LBE22129:
.LBB22130:
.LBI22130:
.LBB22131:
	ldr	r3, [r8, #2288]
	str	r3, [sp, #304]
.LVL10408:
.LBE22131:
.LBE22130:
.LBB22132:
.LBI22079:
.LBB22082:
.LBE22082:
.LBE22132:
.LBB22133:
.LBI22093:
.LBB22095:
.LBE22095:
.LBE22133:
.LBB22134:
.LBI22096:
.LBB22098:
.LBE22098:
.LBE22134:
.LBB22135:
.LBI22135:
.LBB22136:
.LBE22136:
.LBE22135:
.LBB22138:
.LBI22117:
.LBB22119:
.LBE22119:
.LBE22138:
.LBB22139:
.LBI22120:
.LBB22122:
.LBE22122:
.LBE22139:
.LBB22140:
.LBI22102:
.LBB22105:
.LBE22105:
.LBE22140:
.LBB22141:
.LBI22141:
.LBB22142:
.LBE22142:
.LBE22141:
.LBB22144:
.LBI22114:
.LBB22116:
.LBE22116:
.LBE22144:
.LBB22145:
.LBI22145:
.LBB22146:
.LBE22146:
.LBE22145:
.LBB22148:
.LBB22137:
	ldr	r3, .L10282+44
	str	r3, [sp, #332]
.LBE22137:
.LBE22148:
.LBB22149:
.LBB22143:
	add	r3, r3, #3552
	add	r3, r3, #4
	str	r3, [sp, #352]
.LBE22143:
.LBE22149:
.LBB22150:
.LBB22147:
	ldr	r3, .L10282+48
	str	r3, [sp, #360]
.LVL10409:
.LBE22147:
.LBE22150:
.LBB22151:
.LBI22151:
.LBB22152:
.LBE22152:
.LBE22151:
.LBB22154:
.LBI22154:
.LBB22155:
	ldr	r3, [r8, #2292]
	str	r3, [sp, #364]
.LVL10410:
.LBE22155:
.LBE22154:
.LBB22156:
.LBI22156:
.LBB22157:
.LBE22157:
.LBE22156:
.LBB22159:
.LBI22089:
.LBB22092:
.LBE22092:
.LBE22159:
.LBB22160:
.LBI22108:
.LBB22111:
.LBE22111:
.LBE22160:
.LBB22161:
.LBB22153:
	ldr	r3, .L10282+52
	str	r3, [sp, #370]	@ unaligned
.LBE22153:
.LBE22161:
.LBB22162:
.LBB22158:
	ldr	r3, .L10282+12
	str	r3, [sp, #380]
.LVL10411:
.LBE22158:
.LBE22162:
.LBB22163:
.L10007:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10412:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10413:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10414:
	bne	.L10007
.LBE22163:
	mov	r1, #1
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10415:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10008
.LVL10416:
.LBB22164:
.LBI22164:
.LBB22165:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10008
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10277
.LVL10417:
.L10008:
.LBE22165:
.LBE22164:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10418:
.L10009:
	mov	r0, #3
	ldrb	r1, [r8, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10419:
.LBB22166:
	mov	r4, #0
.LVL10420:
.L10010:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10421:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10422:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10423:
	bne	.L10010
	b	.L10021
.LVL10424:
.L10272:
.LBE22166:
.LBE22049:
.LBE22048:
.LBB22169:
.LBB21632:
.LBB21608:
.LBI21608:
.LBB21609:
.LBE21609:
.LBE21608:
.LBB21611:
.LBB21612:
	ldr	r3, [sp, #296]
.LVL10425:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #296]
.LVL10426:
.LBE21612:
.LBE21611:
.LBB21614:
.LBB21615:
	ldr	r3, .L10282+12
	str	r3, [sp, #280]
.LBE21615:
.LBE21614:
.LBB21617:
.LBB21618:
	str	r3, [sp, #300]
.LBE21618:
.LBE21617:
.LBB21620:
.LBB21610:
	ldr	r3, .L10282+56
	str	r3, [sp, #272]
.LVL10427:
.LBE21610:
.LBE21620:
.LBB21621:
.LBI21614:
.LBB21616:
.LBE21616:
.LBE21621:
.LBB21622:
.LBI21622:
.LBB21623:
.LBE21623:
.LBE21622:
.LBB21625:
.LBI21611:
.LBB21613:
.LBE21613:
.LBE21625:
.LBB21626:
.LBI21617:
.LBB21619:
.LBE21619:
.LBE21626:
.LBB21627:
.LBB21624:
	ldr	r3, .L10282+60
	str	r3, [sp, #292]
	b	.L9979
.LVL10428:
.L10273:
.LBE21624:
.LBE21627:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10429:
	b	.L9984
.LVL10430:
.L10269:
.LBE21632:
.LBE22169:
	bl	drawHologramBatch
.LVL10431:
	b	.L9963
.LVL10432:
.L10268:
	bl	drawTexScrollBatch
.LVL10433:
	b	.L9963
.LVL10434:
.L10262:
.LBB22170:
.LBB21861:
.LBB21856:
.LBB21852:
.LBB21846:
.LBB21839:
.LBB21833:
.LBB21828:
.LBB21823:
	mov	r0, #121
	mov	fp, #1
	b	.L9938
.LVL10435:
.L10231:
.LBE21823:
.LBE21828:
.LBE21833:
.LBE21839:
.LBE21846:
.LBE21852:
.LBE21856:
.LBE21861:
.LBE22170:
.LBB22171:
.LBB21732:
.LBB21731:
.LBB21692:
.LBB21690:
	cmp	r3, #255
.LBB21687:
.LBB21682:
.LBB21677:
.LBB21674:
	movne	r5, #255
.LBE21674:
.LBE21677:
.LBE21682:
.LBE21687:
	bne	.L10061
.LVL10436:
.L10037:
.LBB21688:
.LBB21683:
.LBB21678:
.LBB21675:
	mov	r3, #-16777216
	b	.L10062
.LVL10437:
.L10230:
.LBE21675:
.LBE21678:
.LBE21683:
.LBE21688:
	cmp	r3, #0
	bne	.L10061
.LVL10438:
.L10035:
.LBB21689:
.LBB21684:
.LBB21679:
.LBB21676:
	mov	r3, #0
	b	.L10062
.LVL10439:
.L10258:
.LBE21676:
.LBE21679:
.LBE21684:
.LBE21689:
.LBE21690:
.LBE21692:
.LBE21731:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10440:
	b	.L10041
.LVL10441:
.L10002:
.LBE21732:
.LBE22171:
.LBB22172:
.LBB22167:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10003
.LVL10442:
.L10004:
.LBE22167:
.LBE22172:
.LBB22173:
.LBB21918:
.LBB21917:
	mov	r3, #0
	b	.L10005
.LVL10443:
.L9918:
.LBE21917:
.LBE21918:
.LBE22173:
.LBB22174:
.LBB21862:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	movne	r1, #1
	strne	r1, [sp, #76]
	bne	.L9920
	b	.L9916
.LVL10444:
.L10068:
.LBB21857:
	mov	r1, #1
	b	.L9919
.LVL10445:
.L10023:
.LBE21857:
.LBE21862:
.LBE22174:
.LBB22175:
	cmp	r3, #0
	beq	.L10043
.LVL10446:
	cmp	r3, #2
	bne	.L10045
.LVL10447:
.L10044:
	add	r3, r10, #15808
	add	r3, r3, #56
	subs	r3, r7, r3
	movne	r3, #1
.L10046:
.LVL10448:
.LBB22176:
.LBI22176:
.LBB22177:
	ldr	r2, [r7, #12]
.LBE22177:
.LBE22176:
	ldrb	r5, [fp, #3772]	@ zero_extendqisi2
.LBB22180:
.LBB22178:
	rsb	r3, r3, #0
.LVL10449:
	and	r3, r3, #6
.LVL10450:
	bic	r2, r2, #6
	orr	r3, r2, r3
.LBE22178:
.LBE22180:
	cmp	r5, #0
.LBB22181:
.LBB22179:
	str	r3, [r7, #12]
.LVL10451:
.LBE22179:
.LBE22181:
	beq	.L10047
	ldr	r2, [fp, #3768]
	ldr	r3, [fp, #424]
	cmp	r2, r3
	beq	.L10048
.LVL10452:
.LBB22182:
	ldr	r3, .L10282+64
	ldrb	r2, [r3, #-1103]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10278
.L10049:
.LBE22182:
	ldr	r0, [fp, #424]
	bl	C3D_BindProgram
.LVL10453:
.L10047:
	mov	r4, r5
.L10048:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	sub	r3, r3, #12
	cmp	r3, #1
	bls	.L10050
.L10052:
	mov	r6, #1
.L10051:
.LVL10454:
.LBB22183:
	mov	r5, #0
.LBB22184:
	add	r7, r10, #20992
	add	r7, r7, #124
.LVL10455:
.L10058:
.LBE22184:
	cmp	r6, #1
	beq	.L10053
.LBB22185:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10456:
	ldrb	r2, [r7, r5]	@ zero_extendqisi2
	mov	r1, #1
	cmp	r2, #0
	movne	r2, #1
	lslne	r2, r2, r5
	cmp	r5, #0
	ldrbeq	r3, [r8, #639]	@ zero_extendqisi2
	mov	r0, #0
	orreq	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10457:
.L10053:
.LBE22185:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3644]
	cmp	r3, #0
	beq	.L10056
.LVL10458:
.LBB22186:
.LBI22186:
.LBB22187:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10056
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10279
.LVL10459:
.L10056:
.LBE22187:
.LBE22186:
	mov	r0, r10
	ldr	r3, [sp, #64]
	ldr	r2, [fp, #3608]
	bl	drawWithTexture
.LVL10460:
.L10057:
	add	r5, r5, #1
.LVL10461:
	cmp	r6, r5
	bne	.L10058
.LBE22183:
	cmp	r6, #1
	beq	.L10059
	mov	r5, #0
.LVL10462:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10463:
.LBB22188:
.LBI22188:
.LBB22189:
	mov	r1, #1
	ldrb	r2, [r8, #638]	@ zero_extendqisi2
	ldrb	r3, [r8, #637]	@ zero_extendqisi2
	lsl	r2, r2, #2
	orr	r2, r2, r3, lsl r1
	ldrb	r3, [r8, #636]	@ zero_extendqisi2
	mov	r0, r5
	orr	r2, r2, r3
	ldrb	r3, [r8, #639]	@ zero_extendqisi2
	orr	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10464:
.L10059:
.LBE22189:
.LBE22188:
	cmp	r4, #0
	beq	.L9963
	ldr	r0, [fp, #3768]
	bl	C3D_BindProgram
.LVL10465:
	b	.L9963
.LVL10466:
.L10279:
.LBB22190:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10467:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawBothEyes
.LVL10468:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L10057
.LVL10469:
.L10050:
.LBE22190:
	ldrb	r3, [r8, #1624]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10052
	ldrb	r3, [r8, #1625]	@ zero_extendqisi2
	cmp	r3, #0
	moveq	r6, #3
	movne	r6, #1
	b	.L10051
.LVL10470:
.L10043:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10044
.LVL10471:
.L10045:
	mov	r3, #0
	b	.L10046
.LVL10472:
.L10278:
.LBB22191:
	mov	r2, #1
	ldr	r0, .L10282+68
	strb	r2, [r3, #-1103]
	bl	logWarn
.LVL10473:
	b	.L10049
.LVL10474:
.L10257:
.LBE22191:
.LBE22175:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawMultiBatch
.LVL10475:
	b	.L9963
.LVL10476:
.L10276:
.LBB22192:
.LBB22047:
.LBB21966:
.LBI21966:
.LBB21967:
.LBE21967:
.LBE21966:
	mov	r3, #1
	mov	r1, #0
	mov	r2, r3
	mov	r0, r1
	str	r3, [sp, #4]
.LBB21969:
.LBB21968:
	str	r5, [sp, #272]
.LVL10477:
.LBE21968:
.LBE21969:
	bl	C3D_AlphaBlend
.LVL10478:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10479:
	b	.L10016
.L10275:
.LBB21970:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBB21971:
.LBB21972:
	mov	r2, #8
.LBE21972:
.LBE21971:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
.LBB21975:
.LBB21976:
	mov	r4, #1
.LBE21976:
.LBE21975:
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB21979:
.LBB21980:
	ldr	r1, [r6, #12]
.LBE21980:
.LBE21979:
	lsrne	r3, r3, #5
.LVL10480:
.LBB21982:
.LBI21979:
.LBB21981:
	rsb	r3, r3, #0
.LVL10481:
	bic	r1, r1, #6
	and	r3, r3, #6
.LVL10482:
	orr	r3, r1, r3
	str	r3, [r6, #12]
.LVL10483:
.LBE21981:
.LBE21982:
.LBB21983:
.LBI21983:
.LBB21984:
.LBE21984:
.LBE21983:
.LBB21986:
.LBI21975:
.LBB21977:
.LBE21977:
.LBE21986:
	ldrb	r3, [r8, #2412]	@ zero_extendqisi2
	lsl	r3, r3, r2
	orr	r3, r3, #-16777216
.LBB21987:
.LBB21988:
	str	r3, [sp, #324]
.LBE21988:
.LBE21987:
.LBB21990:
.LBB21985:
	ldr	r3, .L10282+72
	str	r3, [sp, #272]
.LBE21985:
.LBE21990:
.LBB21991:
.LBB21978:
	add	r3, sp, #280
	strh	r4, [r3]	@ movhi
.LVL10484:
.LBE21978:
.LBE21991:
.LBB21992:
.LBI21992:
.LBB21993:
.LBE21993:
.LBE21992:
.LBB21996:
.LBB21973:
	add	r3, sp, #300
	strh	r2, [r3]	@ movhi
.LBE21973:
.LBE21996:
.LBB21997:
.LBB21998:
	add	r3, sp, #320
	strh	r2, [r3]	@ movhi
.LBE21998:
.LBE21997:
.LBB22000:
.LBB21994:
	ldr	r3, .L10282+76
.LBE21994:
.LBE22000:
.LBB22001:
.LBB22002:
	add	r2, sp, #292
.LBE22002:
.LBE22001:
.LBB22004:
.LBB21995:
	str	r3, [sp, #284]
.LVL10485:
.LBE21995:
.LBE22004:
.LBB22005:
.LBI22001:
.LBB22003:
	ldr	r3, .L10282+80
	strh	r3, [r2]	@ movhi
.LVL10486:
.LBE22003:
.LBE22005:
.LBB22006:
.LBI21971:
.LBB21974:
.LBE21974:
.LBE22006:
.LBB22007:
.LBI22007:
.LBB22008:
	ldr	r3, .L10282+84
.LBE22008:
.LBE22007:
.LBB22010:
.LBB22011:
	add	r2, sp, #312
.LVL10487:
.LBE22011:
.LBE22010:
.LBB22013:
.LBB22009:
	str	r3, [sp, #304]
.LVL10488:
.LBE22009:
.LBE22013:
.LBB22014:
.LBI22010:
.LBB22012:
	ldr	r3, .L10282+88
	strh	r3, [r2]	@ movhi
.LVL10489:
.LBE22012:
.LBE22014:
.LBB22015:
.LBI21997:
.LBB21999:
.LBE21999:
.LBE22015:
.LBB22016:
.LBI21987:
.LBB21989:
.LBE21989:
.LBE22016:
.LBB22017:
.LBI22017:
.LBB22018:
	ldr	r3, .L10282+4
	str	r3, [sp, #332]
.LVL10490:
.LBE22018:
.LBE22017:
.LBB22019:
.LBI22019:
.LBB22020:
	ldr	r3, .L10282+12
	str	r3, [sp, #340]
.LVL10491:
.LBE22020:
.LBE22019:
	ldr	r3, [sp, #100]
	ldr	r0, [r3, #536]
	bl	C3D_BindProgram
.LVL10492:
	add	r3, r8, #2400
.LBB22021:
.LBB22022:
	mov	lr, #1065353216
.LBE22022:
.LBE22021:
	vldr.32	s15, [r3, #8]
.LBB22033:
.LBB22027:
	vldr.32	s13, .L10282
.LBE22027:
.LBE22033:
	vldr.32	s14, [r3, #4]
.LVL10493:
	ldr	r3, [sp, #100]
.LBB22034:
.LBB22028:
	ldr	r2, .L10282+20
.LBE22028:
.LBE22034:
	add	ip, r3, #540
	ldrsb	r3, [ip]
.LVL10494:
.LBB22035:
.LBI22021:
.LBB22029:
.LBB22023:
.LBI22023:
.LBB22024:
	ldr	r1, .L10282+16
.LBE22024:
.LBE22023:
.LBE22029:
.LBE22035:
	ldrsb	ip, [ip, #1]
.LBB22036:
.LBB22030:
.LBB22026:
.LBB22025:
	strb	r4, [r1, r3]
.LVL10495:
.LBE22025:
.LBE22026:
.LBE22030:
.LBE22036:
	mov	r0, #0
.LBB22037:
.LBB22031:
	add	r3, r2, r3, lsl #4
.LVL10496:
.LBE22031:
.LBE22037:
.LBB22038:
.LBB22039:
.LBB22040:
.LBB22041:
	strb	r4, [r1, ip]
.LBE22041:
.LBE22040:
	add	ip, r2, ip, lsl #4
.LBE22039:
.LBE22038:
	mov	r1, r6
.LBB22045:
.LBB22032:
	vstr.32	s14, [r3, #4]
	vstr.32	s13, [r3]
	str	lr, [r3, #12]	@ float
	str	lr, [r3, #8]	@ float
.LVL10497:
.LBE22032:
.LBE22045:
.LBB22046:
.LBI22038:
.LBB22044:
.LBB22043:
.LBI22040:
.LBB22042:
.LBE22042:
.LBE22043:
	vstr.32	s15, [ip, #4]
	vstr.32	s13, [ip]
	str	lr, [ip, #12]	@ float
	str	lr, [ip, #8]	@ float
.LVL10498:
.LBE22044:
.LBE22046:
	bl	C3D_TexBind
.LVL10499:
	mov	r1, r6
	mov	r0, r4
	bl	C3D_TexBind
.LVL10500:
	mov	r1, r6
	mov	r0, #2
	bl	C3D_TexBind
.LVL10501:
	b	.L10016
.LVL10502:
.L10274:
.LBE21970:
.LBE22047:
.LBE22192:
.LBB22193:
.LBB21919:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10503:
	b	.L9999
.LVL10504:
.L10277:
.LBE21919:
.LBE22193:
.LBB22194:
.LBB22168:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10505:
	b	.L10009
.LVL10506:
.L10067:
.LBE22168:
.LBE22194:
.LBB22195:
.LBB21863:
	mov	r1, #0
	b	.L9919
.LVL10507:
.L9947:
.LBB21858:
.LBB21853:
.LBB21847:
.LBB21840:
	ldr	r3, .L10282+92
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
	b	.L9945
.L10283:
	.align	2
.L10282:
	.word	0
	.word	983055
	.word	196612
	.word	65537
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	917571
	.word	__C3D_Context
	.word	131074
	.word	196835
	.word	65541
	.word	16711935
	.word	131076
	.word	983042
	.word	196611
	.word	6226015
	.word	.LANCHOR13
	.word	.LC308
	.word	196836
	.word	-16776961
	.word	4069
	.word	-65536
	.word	4067
	.word	.LC303
.LBE21840:
.LBE21847:
.LBE21853:
.LBE21858:
.LBE21863:
.LBE22195:
.LFE442:
	.size	flushBatch, .-flushBatch
presentBottom:
.LVL19074:
.LFB1053:
	@ args = 0, pretend = 0, frame = 72
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10}
	add	r5, r0, #12288
	ldr	r10, [r5, #440]
	sub	sp, sp, #84
	cmp	r10, #0
	beq	.L18329
	ldrb	r4, [r5, #3560]	@ zero_extendqisi2
	cmp	r4, #0
	beq	.L18449
.LVL19075:
.L18329:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL19076:
.L18449:
	str	r2, [sp, #8]
.LBB32312:
.LBB32313:
	ldrb	r2, [r5, #3204]	@ zero_extendqisi2
.LVL19077:
	mov	r9, r1
	cmp	r2, #0
	mov	r6, r0
.LBE32313:
.LBE32312:
.LVL19078:
.LBB32362:
.LBI32312:
.LBB32356:
	beq	.L18331
.LVL19079:
	ldr	r0, [r5, #3324]
.LVL19080:
	cmp	r0, #0
	strbeq	r0, [r5, #3204]
	beq	.L18331
	ldr	fp, [r0, #-16]
.LVL19081:
.LBE32356:
.LBE32362:
	vldr.32	s7, [r1, #4]	@ int
.LBB32363:
.LBB32357:
.LBB32314:
	cmp	fp, #0
.LBE32314:
.LBE32357:
.LBE32363:
	vldr.32	s6, [r1, #8]	@ int
.LBB32364:
.LBB32358:
	strb	r4, [r5, #3204]
.LBB32316:
.LVL19082:
	ble	.L18331
.LBE32316:
	vldr.32	s11, .L18457
	vldr.32	s18, .L18457+4
	vmov.f32	s8, s11
	vmov.f32	s10, s18
	add	r0, r0, #20
	add	r8, sp, #64
	add	r7, sp, #48
.LVL19083:
.L18333:
.LBB32317:
.LBB32315:
	add	r1, r0, #16
	stm	sp, {r7, r8}
	add	r3, sp, #44
	add	r2, sp, #40
	bl	recOpBounds
.LVL19084:
	vldr.32	s12, [sp, #40]
.LVL19085:
	vldr.32	s13, [sp, #44]
	vcmpe.f32	s12, s10
	vldr.32	s14, [sp, #48]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s18
	vldr.32	s15, [sp, #64]
	vmovle.f32	s10, s12
.LVL19086:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s8, s14
	vmovle.f32	s18, s13
.LVL19087:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s15
	vmovle.f32	s8, s14
.LVL19088:
	vmrs	APSR_nzcv, FPSCR
.LBE32315:
	add	r4, r4, #1
.LVL19089:
	vmovle.f32	s11, s15
.LVL19090:
	cmp	fp, r4
	add	r0, r0, #72
	bne	.L18333
.LBE32317:
.LVL19091:
	vldr.32	s13, .L18457+8
	vcmpe.f32	s10, #0
	vcvt.f32.s32	s15, s7
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s18, s13
	vcvt.f32.s32	s14, s6
	vmovle.f32	s10, s13
.LVL19092:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s8
	vmovle.f32	s18, s13
.LVL19093:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s11
	vmovle.f32	s8, s15
.LVL19094:
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s11, s14
.LVL19095:
	vcmpe.f32	s18, s11
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s10, s8
	movge	r2, #1
	movlt	r2, #0
	vmrs	APSR_nzcv, FPSCR
	orrge	r2, r2, #1
	cmp	r2, #0
	bne	.L18331
.LVL19096:
	vsub.f32	s14, s8, s10
	vldr.32	s13, .L18457+12
	vcmpe.f32	s14, s13
	vmrs	APSR_nzcv, FPSCR
	ble	.L18442
	vldr.32	s13, .L18457+44
	vdiv.f32	s16, s13, s14
.LVL19097:
.L18341:
	vsub.f32	s11, s11, s18
.LVL19098:
	vldr.32	s14, .L18457+48
	vmul.f32	s13, s11, s16
	vcmpe.f32	s13, s14
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s19, s13
	vdivgt.f32	s16, s14, s11
.LVL19099:
	vmulgt.f32	s19, s11, s16
.L18343:
	vldr.32	s13, .L18457+44
	vmov.f32	s0, s13
	vldr.32	s14, .L18457+40
	vmls.f32	s0, s15, s16
	vmul.f32	s0, s0, s14
	vstr.32	s8, [sp, #12]	@ int
	vstr.32	s10, [sp, #8]	@ int
.LVL19100:
	vstr.32	s13, [sp, #16]	@ int
	bl	floorf
.LVL19101:
	vldr.32	s10, [sp, #8]	@ int
	vmul.f32	s14, s10, s16
	vadd.f32	s15, s0, s14
	vcmpe.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s17, s0
.LVL19102:
	vldr.32	s8, [sp, #12]	@ int
	bmi	.L18345
	vmov.f32	s15, s0
	vldr.32	s13, [sp, #16]	@ int
	vmla.f32	s15, s8, s16
	vcmpe.f32	s15, s13
	vmrs	APSR_nzcv, FPSCR
	bgt	.L18345
.LVL19103:
.L18346:
	vmul.f32	s0, s18, s16
	bl	floorf
.LVL19104:
	ldrb	r9, [r5, #3480]	@ zero_extendqisi2
.LVL19105:
	vmov.f32	s18, s0
.LVL19106:
	cmp	r9, #0
	vldr.32	s15, .L18457+48
	bne	.L18450
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L18457+40
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL19107:
.LBB32318:
.LBB32319:
	mov	r2, #1
	mov	r3, #2
.LBE32319:
.LBE32318:
	add	r1, r5, #3488
	vstr.32	s0, [r1]
.LBB32322:
.LBB32320:
	mov	r0, r6
	strb	r2, [r5, #3480]
	strb	r9, [r5, #2932]
	strb	r3, [r5, #2956]
.LBE32320:
.LBE32322:
	vsub.f32	s18, s0, s18
.LVL19108:
.LBB32323:
.LBI32318:
.LBB32321:
	bl	applyBottomBacklight
.LVL19109:
.LBE32321:
.LBE32323:
	ldr	r10, [r5, #440]
.L18390:
	ldr	r2, [r5, #3500]
	sub	r1, r2, #1
	cmp	r1, #59
	bhi	.L18350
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
.L18350:
	mov	r2, #18
	mov	r3, #0
	str	r2, [r5, #3484]
	ldr	r2, [r5, #3492]
	str	r3, [r5, #3500]
	add	r2, r2, #1
	str	r2, [r5, #3492]
.LVL19110:
.LBB32324:
.LBI32324:
.LBB32325:
	mov	r1, #3
	mov	r2, #255
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL19111:
.LBE32325:
.LBE32324:
.LBB32326:
.LBI32326:
.LBB32327:
	add	r3, r6, #16384
	str	r3, [sp, #8]
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18352
.LVL19112:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL19113:
.L18352:
.LBE32327:
.LBE32326:
	mov	r0, r6
	bl	copyState
.LVL19114:
	mov	r0, r6
	bl	screenProjection
.LVL19115:
	mov	r9, #1
	mov	r3, #7
	mov	r1, #0
	mov	r2, #6
	mov	r0, r1
	str	r3, [sp, #4]
	str	r9, [sp]
	bl	C3D_AlphaBlend
.LVL19116:
	mov	r1, #0
	mov	r10, r1
.LBB32328:
	mov	fp, r10
.LVL19117:
.LBE32328:
	add	r3, r6, #20480
	ldrb	ip, [r3, #1616]	@ zero_extendqisi2
	add	r2, r6, #24576
	add	r0, r6, #28672
	str	ip, [sp, #24]
.LVL19118:
	ldrb	ip, [r2, #1464]	@ zero_extendqisi2
	strb	r1, [r3, #1616]
	strb	r1, [r2, #1464]
	str	r1, [r0, #544]
	ldr	r1, [sp, #8]
	str	ip, [sp, #28]
.LVL19119:
	strb	r9, [r1, #3416]
.LBB32344:
.LVL19120:
	str	r3, [sp, #32]
	str	r2, [sp, #36]
.LVL19121:
.L18364:
.LBB32329:
	mov	r0, r7
	mov	r1, r8
	ldr	r2, [r5, #3324]
	add	r9, r2, r10
.LVL19122:
.LBB32330:
	add	r3, r9, #20
	add	ip, r9, #36
.LVL19123:
.L18353:
	vldmia.32	r3!, {s14}
	vmov.f32	s15, s17
	vmla.f32	s15, s16, s14
	vstmia.32	r0!, {s15}
	vmov.f32	s15, s18
	vldr.32	s14, [r3, #12]
	vmla.f32	s15, s16, s14
	cmp	r3, ip
	vstmia.32	r1!, {s15}
	bne	.L18353
.LBE32330:
.LVL19124:
.LBB32331:
.LBI32331:
.LBB32332:
	vldr.32	s14, [r9, #20]
	vldr.32	s15, [r9, #32]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18354
	vldr.32	s14, [r9, #24]
	vldr.32	s15, [r9, #28]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18354
	vldr.32	s14, [r9, #36]
	vldr.32	s15, [r9, #40]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18354
	vldr.32	s14, [r9, #44]
	vldr.32	s15, [r9, #48]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18354
.LVL19125:
.LBE32332:
.LBE32331:
.LBB32333:
	vldr.32	s14, [sp, #64]
	vldr.32	s15, [sp, #52]
	vldr.32	s13, [sp, #76]
	vldr.32	s0, [sp, #48]
	vsub.f32	s20, s13, s14
	vsub.f32	s19, s15, s0
.LVL19126:
	vstr.32	s14, [sp, #12]	@ int
	bl	roundf
.LVL19127:
	vstr.32	s0, [sp, #20]	@ int
.LVL19128:
	vldr.32	s0, [sp, #12]
	bl	roundf
.LVL19129:
	vstr.32	s0, [sp, #16]	@ int
.LVL19130:
	vmov.f32	s0, s19
	bl	roundf
.LVL19131:
	vmov.f32	s15, s0
	vsub.f32	s13, s19, s15
	vldr.32	s21, .L18457+16
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s15, s19
	vmov.f32	s0, s20
	vstr.32	s15, [sp, #12]	@ int
.LVL19132:
	bl	roundf
.LVL19133:
	vsub.f32	s13, s20, s0
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s12, [sp, #20]	@ int
	vldr.32	s14, [sp, #16]	@ int
	vldr.32	s15, [sp, #12]	@ int
	vmovle.f32	s0, s20
.LVL19134:
	vadd.f32	s15, s12, s15
	vstr.32	s14, [sp, #68]
	vstr.32	s14, [sp, #64]
	vadd.f32	s14, s14, s0
	vstr.32	s12, [sp, #60]
	b	.L18458
.L18459:
	.align	2
.L18457:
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
.L18458:
	vstr.32	s12, [sp, #48]
	vstr.32	s15, [sp, #56]
	vstr.32	s15, [sp, #52]
	vstr.32	s14, [sp, #76]
	vstr.32	s14, [sp, #72]
.LVL19135:
.L18354:
.LBE32333:
	ldr	r1, [r9]
	cmp	r1, #-2147483648
	beq	.L18451
.LVL19136:
.LBB32334:
.LBI32334:
.LBB32335:
.LBE32335:
.LBE32334:
	ldr	r3, .L18457+20
.LBB32337:
.LBB32336:
	sub	r0, r1, #-2147483647
.LBE32336:
.LBE32337:
	cmp	r0, r3
	bls	.L18452
	cmp	r1, #0
	blt	.L18360
	add	r0, r6, #728
	bl	CtrTextures_acquire
.LVL19137:
	mov	r1, r0
.LVL19138:
.L18361:
	cmp	r1, #0
	beq	.L18358
	vldr.32	s15, [sp, #48]
	vldr.32	s14, [sp, #52]
	vsub.f32	s14, s14, s15
	vldr.32	s2, [r9, #12]
	vcmp.f32	s14, #0
	vldr.32	s0, [r9, #4]
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s15, s2, s0
	vdivne.f32	s15, s15, s14
.LVL19139:
	vldr.32	s14, .L18457+24
	vabs.f32	s15, s15
.LVL19140:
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
.LVL19141:
	cmp	r0, r3
	beq	.L18363
	mov	r0, r6
	str	r1, [sp, #12]
	str	r3, [sp, #16]
	bl	flushBatch
.LVL19142:
	ldr	r2, [sp, #8]
	ldr	r3, [sp, #16]
	ldr	r1, [sp, #12]
	strb	r3, [r2, #3416]
	vldr.32	s0, [r9, #4]
	vldr.32	s2, [r9, #12]
.LVL19143:
.L18363:
	add	r2, r9, #52
	vldr.32	s3, [r9, #16]
	vldr.32	s1, [r9, #8]
	mov	r3, r8
	str	r2, [sp]
	mov	r0, r6
	mov	r2, r7
	bl	emitPageTiles
.LVL19144:
.L18358:
.LBE32329:
	add	fp, fp, #1
.LVL19145:
	cmp	r4, fp
	add	r10, r10, #72
	bne	.L18364
.LBE32344:
	ldr	r3, [sp, #32]
	ldr	r2, [sp, #36]
	mov	r0, r6
	str	r3, [sp, #16]
	str	r2, [sp, #12]
	bl	flushBatch
.LVL19146:
	mov	r1, #0
	ldr	r3, [sp, #8]
	ldr	r2, [sp, #24]
	strb	r1, [r3, #3416]
	ldr	r3, [sp, #16]
	strb	r2, [r3, #1616]
	ldr	r3, [sp, #28]
	ldr	r2, [sp, #12]
	strb	r3, [r2, #1464]
.LBE32358:
.LBE32364:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
.LVL19147:
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL19148:
.L18331:
.LBB32365:
.LBB32359:
	ldr	r2, [r5, #3500]
	cmp	r2, #60
	addle	r2, r2, #1
	strle	r2, [r5, #3500]
	ldrb	r2, [r5, #3480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18336
	ldrb	r2, [r5, #469]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18337
	add	r0, r6, #15232
	ldr	r1, [r6, #112]
	add	r0, r0, #32
	bl	CtrDlglinger_noHold
.LVL19149:
	cmp	r0, #0
	beq	.L18447
	ldr	r3, [r5, #3484]
	sub	r3, r3, #1
	cmp	r3, #0
	str	r3, [r5, #3484]
	ldrgt	r3, [r5, #3496]
	addgt	r3, r3, #1
	strgt	r3, [r5, #3496]
.LVL19150:
	bgt	.L18329
.LVL19151:
.L18447:
.LBB32345:
.LBB32346:
	ldr	r10, [r5, #440]
.L18337:
.LBE32346:
.LBE32345:
.LVL19152:
.LBB32354:
.LBI32345:
.LBB32353:
	mov	r3, #0
.LBB32347:
.LBB32348:
	mov	r2, #255
.LBE32348:
.LBE32347:
	strb	r3, [r5, #3480]
	strb	r3, [r5, #2932]
	strb	r3, [r5, #2956]
.LVL19153:
.LBB32350:
.LBI32347:
.LBB32349:
	mov	r1, #3
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL19154:
.LBE32349:
.LBE32350:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	sub	r3, r3, #1
	cmp	r3, #1
	bhi	.L18340
.LVL19155:
.LBB32351:
.LBI32351:
.LBB32352:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18340
.LVL19156:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL19157:
.L18340:
.LBE32352:
.LBE32351:
	mov	r0, r6
	bl	applyBottomBacklight
.LVL19158:
.LBE32353:
.LBE32354:
.L18336:
.LBE32359:
.LBE32365:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18329
.LBB32366:
.LBB32367:
	ldrb	r3, [r5, #2501]	@ zero_extendqisi2
.LBE32367:
.LBE32366:
	ldrb	r8, [r5, #2932]	@ zero_extendqisi2
.LVL19159:
.LBB32376:
.LBI32366:
.LBB32368:
	cmp	r3, #0
	beq	.L18453
	ldrb	r3, [r5, #2520]	@ zero_extendqisi2
.LBE32368:
.LBE32376:
	ldr	r7, [r9, #4]
.LBB32377:
.LBB32369:
	cmp	r3, #0
	add	r3, r6, #14784
.LBE32369:
.LBE32377:
	ldr	r4, [r9, #8]
.LBB32378:
.LBB32370:
	add	fp, r3, #8
.LVL19160:
	bne	.L18454
	cmp	r8, #0
	beq	.L18370
	add	r2, r6, #20480
	ldr	r2, [r2, #348]
	ldr	r1, [r5, #2952]
	sub	r2, r2, r1
	cmp	r2, #600
	bcc	.L18371
.L18370:
	vldr.32	s16, [r3, #8]
.LVL19161:
.L18369:
	vldr.32	s14, .L18457+28
	vldr.32	s11, [fp, #12]
	vldr.32	s17, [fp, #8]
	vldr.32	s15, .L18457+32
	vsub.f32	s13, s14, s16
	vldr.32	s12, [fp, #4]
	vadd.f32	s17, s17, s14
	vadd.f32	s15, s11, s15
	vadd.f32	s13, s13, s17
	vsub.f32	s15, s15, s12
	vldr.32	s1, .L18457+48
	vldr.32	s0, .L18457+44
	vsub.f32	s10, s12, s14
	vdiv.f32	s0, s0, s13
	vdiv.f32	s1, s1, s15
	vsub.f32	s16, s16, s14
.LVL19162:
	vstr.32	s10, [sp, #12]	@ int
.LVL19163:
	vadd.f32	s18, s11, s14
.LVL19164:
	bl	fminf
.LVL19165:
	vldr.32	s14, .L18457+36
.LVL19166:
	vcmpe.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s10, [sp, #12]	@ int
	bgt	.L18372
	vldr.32	s14, .L18457+40
	vcmpe.f32	s14, s0
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s14, s0
.L18372:
.LVL19167:
	cmp	r8, #0
	beq	.L18448
.LVL19168:
	add	r3, r5, #2928
	vldr.32	s15, [r3, #12]
	vcmpe.f32	s17, s15
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18448
	add	r10, r6, #15232
	vldr.32	s6, .L18457+44
	vldr.32	s7, [r10, #4]
	vdiv.f32	s12, s6, s7
	vadd.f32	s9, s12, s15
	vcmpe.f32	s16, s9
	vmrs	APSR_nzcv, FPSCR
	bgt	.L18373
	vldr.32	s13, [r10]
	vcmpe.f32	s18, s13
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18373
	vldr.32	s5, .L18457+48
	vdiv.f32	s11, s5, s7
	vadd.f32	s8, s11, s13
	vcmpe.f32	s10, s8
	vmrs	APSR_nzcv, FPSCR
	bgt	.L18373
.LVL19169:
	vcmpe.f32	s7, s14
	vmrs	APSR_nzcv, FPSCR
	ble	.L18375
	vdiv.f32	s12, s6, s14
	vdiv.f32	s11, s5, s14
	vstr.32	s14, [r10, #4]
.LVL19170:
	vadd.f32	s9, s15, s12
	vadd.f32	s8, s13, s11
.LVL19171:
.L18375:
	vcmpe.f32	s17, s9
	mov	r3, #45
	vmrs	APSR_nzcv, FPSCR
	str	r3, [r5, #2936]
.LVL19172:
	vsubgt.f32	s15, s17, s12
	addgt	r3, r5, #2928
	vstrgt.32	s15, [r3, #12]
.L18376:
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	addmi	r3, r5, #2928
	vmovmi.f32	s15, s16
	vstrmi.32	s16, [r3, #12]
.L18378:
	vcmpe.f32	s18, s8
	vmrs	APSR_nzcv, FPSCR
	vsubgt.f32	s13, s18, s11
	vstrgt.32	s13, [r10]
.LVL19173:
.L18380:
	vcmpe.f32	s10, s13
	vmrs	APSR_nzcv, FPSCR
	vstrmi.32	s10, [r10]
	vmovmi.f32	s13, s10
.L18382:
	vmov	s14, r7	@ int
.LVL19174:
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
.LVL19175:
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18396
	bl	floorf
.LVL19176:
	vmov.f32	s17, s0
.LVL19177:
.L18384:
	vcmpe.f32	s16, #0
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18397
	vmov.f32	s0, s16
	bl	floorf
.LVL19178:
.L18385:
.LBE32370:
.LBE32378:
.LBB32379:
.LBB32380:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
.LBE32380:
.LBE32379:
.LBB32383:
.LBB32371:
	add	r3, r5, #2928
	vstr.32	s17, [r3, #12]
	vstr.32	s0, [r10]
.LBE32371:
.LBE32383:
.LVL19179:
.LBB32384:
.LBI32379:
.LBB32381:
	beq	.L18387
.LVL19180:
.L18386:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL19181:
.L18387:
.LBE32381:
.LBE32384:
	mov	r3, #0
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	cmp	r1, #0
	orrle	r8, r8, #1
.LVL19182:
	cmp	r8, #0
	beq	.L18329
.L18391:
	mov	r3, #1
	add	r2, r6, #15232
	lsl	r3, r3, r1
	vldr.32	s14, [r2, #4]
	vldr.32	s13, .L18460
	vmov	s15, r3	@ int
	vcmpe.f32	s14, s13
	vcvt.f32.s32	s15, s15
.LVL19183:
	add	r5, r5, #2928
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s14, s15, s14
.LVL19184:
	vldr.32	s0, [r5, #12]
	vldr.32	s5, .L18460+4
	vldr.32	s1, [r2]
	vldr.32	s3, .L18460+8
	vldr.32	s2, .L18460+12
	ldr	r2, .L18460+28
.LVL19185:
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
.LVL19186:
	b	.L18329
.LVL19187:
.L18345:
.LBB32385:
.LBB32360:
	vsub.f32	s10, s10, s8
	vldr.32	s15, .L18460+12
	vldr.32	s13, .L18460+16
	vmla.f32	s15, s10, s16
	vnmls.f32	s14, s15, s13
	vmov.f32	s0, s14
.LVL19188:
	bl	floorf
.LVL19189:
	vmov.f32	s17, s0
.LVL19190:
	b	.L18346
.LVL19191:
.L18452:
.LBB32355:
.LBB32343:
.LBB32338:
	ldr	r3, .L18460+32
	ldrb	r3, [r3, #993]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18358
	mov	r3, #1
	ldr	r2, .L18460+32
	ldr	r0, .L18460+36
	strb	r3, [r2, #993]
	bl	logWarn
.LVL19192:
	b	.L18358
.L18360:
.LBE32338:
	sxth	r1, r1
	mov	r0, r6
	bl	surfaceSpritePage
.LVL19193:
	mov	r1, r0
	b	.L18361
.L18451:
.LVL19194:
.LBB32339:
.LBI32339:
.LBB32340:
	vldr.32	s3, .L18460+16
.LBE32340:
.LBE32339:
	add	r2, r9, #52
.LVL19195:
.LBB32342:
.LBB32341:
	add	r1, r6, #15808
	str	r2, [sp]
	mov	r3, r8
	mov	r2, r7
.LVL19196:
	mov	r0, r6
	vmov.f32	s2, s3
	vmov.f32	s1, s3
	vmov.f32	s0, s3
	add	r1, r1, #56
	bl	emitQuad
.LVL19197:
.LBE32341:
.LBE32342:
	b	.L18358
.LVL19198:
.L18450:
.LBE32343:
.LBE32355:
	add	r9, r5, #3488
	vldr.32	s14, [r9]
	vadd.f32	s13, s14, s19
	vcmpe.f32	s13, s15
	vmrs	APSR_nzcv, FPSCR
	ble	.L18455
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L18460+16
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL19199:
	vstr.32	s0, [r9]
	vsub.f32	s18, s0, s18
.LVL19200:
	b	.L18390
.LVL19201:
.L18442:
	vldr.32	s16, .L18460+16
	b	.L18341
.LVL19202:
.L18454:
.LBE32360:
.LBE32385:
.LBB32386:
.LBB32372:
	add	fp, r3, #28
.LVL19203:
	add	r3, r6, #20480
	ldr	r3, [r3, #348]
	str	r3, [r5, #2952]
	add	r3, r5, #2512
	vldr.32	s16, [r3, #12]
	b	.L18369
.LVL19204:
.L18455:
.LBE32372:
.LBE32386:
.LBB32387:
.LBB32361:
	vsub.f32	s18, s14, s0
.LVL19205:
	b	.L18390
.LVL19206:
.L18448:
	add	r10, r6, #15232
.L18373:
.LVL19207:
.LBE32361:
.LBE32387:
.LBB32388:
.LBB32373:
	mov	r3, #1
	vldr.32	s11, .L18460+12
	vldr.32	s15, .L18460+8
	strb	r3, [r5, #2932]
	vstr.32	s14, [r10, #4]
	vldr.32	s13, .L18460+20
	vdiv.f32	s12, s11, s14
	vdiv.f32	s11, s15, s14
	vldr.32	s15, [fp]
	vsub.f32	s15, s15, s13
	add	r3, r5, #2928
	vstr.32	s15, [r3, #12]
	vldr.32	s8, .L18460+24
	vldr.32	s13, [fp, #4]
	vsub.f32	s13, s13, s8
	vadd.f32	s9, s15, s12
	vstr.32	s13, [r10]
	vadd.f32	s8, s13, s11
	b	.L18375
.LVL19208:
.L18453:
	cmp	r8, #0
	beq	.L18366
	ldr	r2, [r5, #2936]
	sub	r2, r2, #1
	cmp	r2, #0
	str	r2, [r5, #2936]
.LVL19209:
	strble	r3, [r5, #2932]
	ble	.L18366
.L18367:
.LVL19210:
.LBE32373:
.LBE32388:
.LBB32389:
.LBB32382:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18386
.LVL19211:
.LBE32382:
.LBE32389:
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	b	.L18391
.LVL19212:
.L18366:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
	cmp	r3, #1
	bls	.L18456
	ldr	r3, [r5, #2968]
	add	r3, r3, #1
	str	r3, [r5, #2968]
	b	.L18329
.LVL19213:
.L18397:
.LBB32390:
.LBB32374:
	vldr.32	s0, .L18460+4
	b	.L18385
.LVL19214:
.L18396:
	vldr.32	s17, .L18460+4
.LVL19215:
	b	.L18384
.LVL19216:
.L18456:
.LBE32374:
.LBE32390:
.LBB32391:
.LBI32391:
.LBB32392:
	add	r2, r6, #16384
	ldrb	r2, [r2, #3580]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18389
.LVL19217:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL19218:
.LBE32392:
.LBE32391:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
.LVL19219:
.L18389:
	ldr	r2, [r5, #2964]
	add	r3, r3, #1
	add	r2, r2, #1
	strb	r3, [r5, #2956]
	str	r2, [r5, #2964]
	b	.L18329
.LVL19220:
.L18371:
.LBB32393:
.LBB32375:
	mov	r3, #45
	str	r3, [r5, #2936]
	b	.L18367
.L18461:
	.align	2
.L18460:
	.word	1065353216
	.word	0
	.word	1131413504
	.word	1134559232
	.word	1056964608
	.word	1113587712
	.word	1105199104
	.word	.LANCHOR4+1200
	.word	.LANCHOR27
	.word	.LC470
.LBE32375:
.LBE32393:
.LFE1053:
	.size	presentBottom, .-presentBottom
@@ old helper
emitQuad:
.LVL17665:
.LFB486:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL17666:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL17667:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L17538
.LVL17668:
.L17516:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L17518
	mov	r0, r5
.LVL17669:
	bl	transparentDrawIsNoop
.LVL17670:
	cmp	r0, #0
	bne	.L17515
.L17518:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L17519
	mov	r0, r5
	bl	recordingSurface
.LVL17671:
	cmp	r0, #0
	beq	.L17521
.LBB30295:
	ldr	r3, .L17543+12
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17539
.LVL17672:
.L17515:
.LBE30295:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17673:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17674:
.L17519:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL17675:
	cmp	r0, #0
	bne	.L17515
	mov	r0, r5
	bl	recordingSurface
.LVL17676:
	subs	r1, r0, #0
	beq	.L17521
	vldr.32	s3, .L17543
.LVL17677:
	mov	r3, r7
	mov	r0, r5
.LVL17678:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL17679:
	vmov.f32	s1, s3
.LVL17680:
	vmov.f32	s0, s3
.LVL17681:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL17682:
	b	.L17515
.LVL17683:
.L17521:
	vldr.32	s15, .L17543+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L17540
.L17522:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL17684:
	mov	r2, #6
	bl	reserveBatch
.LVL17685:
	subs	r3, r0, #0
	beq	.L17515
.LBB30296:
.LBI30296:
.LBB30297:
	ldr	r2, .L17543+16
	ldrb	r2, [r2]	@ zero_extendqisi2
.LBE30297:
.LBE30296:
	tst	r2, #1
	bne	.L17541
.LVL17686:
.L17523:
	add	r5, r5, #12288
.LVL17687:
	ldr	r2, [r5, #584]	@ float
.LVL17688:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL17689:
	ldr	r0, [r4]	@ unaligned
.LVL17690:
.LBB30298:
.LBI30298:
.LBB30299:
	vstr.32	s18, [r3, #12]
.LVL17691:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL17692:
.LBE30299:
.LBE30298:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL17693:
	ldr	lr, [r4, #4]	@ unaligned
.LVL17694:
.LBB30300:
.LBI30300:
.LBB30301:
	vstr.32	s19, [r3, #36]
.LVL17695:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL17696:
.LBE30301:
.LBE30300:
	ldr	ip, [r6, #8]	@ float
.LVL17697:
	ldr	lr, [r7, #8]	@ float
.LVL17698:
	ldr	r1, [r4, #8]	@ unaligned
.LVL17699:
.LBB30302:
.LBI30302:
.LBB30303:
	vstr.32	s19, [r3, #60]
.LVL17700:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE30303:
.LBE30302:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL17701:
.LBB30305:
.LBB30304:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL17702:
.LBE30304:
.LBE30305:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L17542
	ldr	lr, [r6]	@ float
.LVL17703:
	ldr	r4, [r7]	@ float
.LVL17704:
.LBB30306:
.LBI30306:
.LBB30307:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL17705:
.LBE30307:
.LBE30306:
	ldr	r0, [r6, #8]	@ float
.LVL17706:
	ldr	lr, [r7, #8]	@ float
.LVL17707:
.LBB30308:
.LBI30308:
.LBB30309:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL17708:
.LBE30309:
.LBE30308:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL17709:
.LBB30310:
.LBI30310:
.LBB30311:
	vstr.32	s18, [r3, #132]
.LVL17710:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL17711:
.LBE30311:
.LBE30310:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17712:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17713:
.L17538:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17516
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17516
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL17714:
	cmp	r1, #0
	bne	.L17516
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL17715:
	b	.L17515
.LVL17716:
.L17540:
	vldr.32	s15, .L17543+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L17522
.LVL17717:
.L17542:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL17718:
.LBB30312:
.LBI30312:
.LBB30313:
	vstr.32	s18, [r3, #84]
.LVL17719:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL17720:
.LBE30313:
.LBE30312:
	b	.L17515
.LVL17721:
.L17541:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL17722:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL17723:
	ldr	r3, [sp, #12]
	b	.L17523
.LVL17724:
.L17539:
.LBB30314:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L17543+20
.LVL17725:
	strb	r2, [r3]
.LBE30314:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL17726:
.LBB30315:
	b	logWarn
.LVL17727:
.L17544:
	.align	2
.L17543:
	.word	0
	.word	981467136
	.word	1065353216
	.word	logged_.27
	.word	shopTrace
	.word	.LC466
.LBE30315:
.LFE486:
	.size	emitQuad, .-emitQuad
flushBatch:
.LVL10468:
.LFB442:
	@ args = 0, pretend = 0, frame = 368
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11}
	add	fp, r0, #12288
	ldr	r3, [fp, #3608]
	sub	sp, sp, #436
	str	r3, [sp, #104]
	ldrb	r3, [fp, #3832]	@ zero_extendqisi2
	mov	r10, r0
	cmp	r3, #0
	ldr	r5, [fp, #3604]
	ldr	r7, [fp, #3644]
	bne	.L10917
.LVL10469:
.L10555:
	ldr	r3, [sp, #104]
	subs	r3, r5, r3
.LVL10470:
	str	r3, [sp, #64]
	beq	.L10585
	cmp	r7, #0
	beq	.L10585
	add	r2, r10, #28672
	ldrb	r3, [r2, #936]	@ zero_extendqisi2
.LVL10471:
	str	r2, [sp, #100]
	cmp	r3, #0
	beq	.L10588
	add	r8, r10, #20480
	ldr	r2, [r2, #932]
	ldr	r3, [r8, #348]
	cmp	r2, r3
	beq	.L10918
.L10588:
	ldr	r3, .L10952+12
	ldr	r3, [r3]
	cmp	r3, #0
	beq	.L10624
	ldr	r4, .L10952+16
	ldr	r5, .L10952+20
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	add	r9, r10, #16384
	bls	.L10625
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10626
.L10624:
.LBB21411:
	ldr	r3, .L10952+24
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10919
.L10627:
.LBE21411:
.LBB21412:
.LBB21413:
	mov	r2, #0
	mov	r3, #1
.LBE21413:
.LBE21412:
	ldr	r1, [fp, #3604]
.LBB21416:
.LBB21414:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
.LBE21414:
.LBE21416:
	str	r1, [fp, #3608]
.LVL10472:
.LBB21417:
.LBI21412:
.LBB21415:
	ldr	r1, [fp, #3644]
	cmp	r0, r2
	str	r1, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
.LBE21415:
.LBE21417:
.LBB21418:
.LBB21419:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
.LVL10473:
.L10554:
.LBE21419:
.LBE21418:
	add	sp, sp, #436
	@ sp needed
	vldm	sp!, {d8-d11}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL10474:
.L10626:
.LBB21423:
.LBI21423:
.LBB21424:
.LBB21425:
.LBI21425:
.LBB21426:
	add	r3, r10, #20480
	ldr	r1, [r3, #356]
	ldr	r2, [r3, #348]
	cmp	r1, r2
.LVL10475:
	ldreq	r6, [r3, #352]
	movne	r6, #9
	addeq	r6, r6, #9
	bl	CtrGpu_queueCapacity
.LVL10476:
.LBE21426:
.LBE21425:
	cmp	r0, r6
	bcs	.L10920
.L10630:
.LBB21427:
	ldr	r3, .L10952+28
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10921
.L10634:
.LBE21427:
.LVL10477:
.LBB21428:
.LBI21428:
.LBB21429:
	mov	r0, r10
	add	r1, sp, #272
	bl	endFrameEarly
.LVL10478:
	mov	r0, r10
	add	r1, sp, #272
	bl	resumeFrame
.LVL10479:
.L10625:
.LBE21429:
.LBE21428:
.LBE21424:
.LBE21423:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	CtrDrawpath_batch
.LVL10480:
	cmp	r0, #0
	bne	.L10635
	ldr	r3, [sp, #100]
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10922
	add	r8, r10, #20480
	ldrb	r3, [r8, #2320]	@ zero_extendqisi2
	sub	r2, r3, #1
	cmp	r3, #4
	cmpne	r2, #1
	bls	.L10923
	mov	r0, r10
	bl	prophecyBatches
.LVL10481:
	cmp	r0, #0
	bne	.L10924
	ldrb	r3, [r8, #1639]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10925
	ldrb	r3, [r8, #2160]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10926
	ldrb	r4, [r8, #2280]	@ zero_extendqisi2
	cmp	r4, #0
	bne	.L10927
	ldrb	r5, [r8, #2401]	@ zero_extendqisi2
	cmp	r5, #0
	bne	.L10928
	ldr	r3, [fp, #3660]
	cmp	r3, #1
	bhi	.L10929
	ldr	r3, [sp, #100]
.LBB21439:
.LBB21440:
	ldr	r7, [fp, #3644]
.LBE21440:
.LBE21439:
	ldr	r3, [r3, #564]
	str	r3, [sp, #72]
	cmp	r3, #0
.LBB21714:
.LBB21715:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBE21715:
.LBE21714:
	beq	.L10695
.LVL10482:
.LBB21891:
.LBI21891:
.LBB21892:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB21893:
.LBB21894:
	ldr	r2, [r7, #12]
.LBE21894:
.LBE21893:
	lsrne	r3, r3, #5
.LVL10483:
.LBB21897:
.LBI21893:
.LBB21895:
	rsb	r3, r3, #0
.LVL10484:
	and	r3, r3, #6
.LVL10485:
	bic	r2, r2, #6
	orr	r2, r2, r3
.LBE21895:
.LBE21897:
.LBB21898:
.LBB21899:
	ldr	r1, [sp, #72]
.LBE21899:
.LBE21898:
.LBB21901:
.LBB21896:
	str	r2, [r7, #12]
.LVL10486:
.LBE21896:
.LBE21901:
.LBB21902:
.LBI21898:
.LBB21900:
	ldr	r2, [r1, #12]
	add	r4, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	add	r6, r10, #16000
	str	r5, [sp, #80]
	add	r5, r10, #16064
	str	r4, [sp, #68]
	str	r4, [sp, #76]
	str	r3, [r1, #12]
.LVL10487:
.LBE21900:
.LBE21902:
.LBB21903:
	add	r6, r6, #60
	add	r5, r5, #12
.LVL10488:
.L10698:
	mov	ip, r4
	ldr	lr, [r6, #4]!
	add	r4, r4, #20
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
	cmp	r6, r5
	str	r3, [ip]
	bne	.L10698
.LBE21903:
.LBB21904:
.LBB21905:
	mov	r3, #0
	str	r3, [sp, #288]
	mov	r3, #512
.LBE21905:
.LBE21904:
	add	r4, r10, #24576
.LBB21909:
.LBB21906:
	str	r3, [sp, #276]
.LBE21906:
.LBE21909:
	ldrb	r3, [r4, #1464]	@ zero_extendqisi2
.LBB21910:
.LBB21911:
	mov	r2, #4
.LBE21911:
.LBE21910:
	cmp	r3, #2
.LBB21914:
.LBB21915:
	ldr	r3, .L10952+32
	add	r1, sp, #272
	strh	r3, [r1]	@ movhi
.LBE21915:
.LBE21914:
.LBB21917:
.LBB21918:
	movne	r3, #3
.LBE21918:
.LBE21917:
.LBB21919:
.LBB21920:
	addeq	r1, sp, #280
	addeq	r1, r1, #2
.LBE21920:
.LBE21919:
.LBB21923:
.LBB21912:
	str	r2, [sp, #280]
.LBE21912:
.LBE21923:
.LBB21924:
.LBB21921:
	strheq	r2, [r1]	@ movhi
	add	r2, sp, #272
	strh	r3, [r2, #2]	@ movhi
.LBE21921:
.LBE21924:
.LBB21925:
.LBB21926:
	ldrb	r3, [r4, #1477]	@ zero_extendqisi2
	add	r2, r2, #2
	cmp	r3, #0
.LBE21926:
.LBE21925:
.LBB21951:
.LBB21907:
	ldr	r5, [sp, #80]
.LBE21907:
.LBE21951:
.LVL10489:
.LBB21952:
.LBI21904:
.LBB21908:
.LBE21908:
.LBE21952:
.LBB21953:
.LBI21914:
.LBB21916:
.LBE21916:
.LBE21953:
.LBB21954:
.LBI21910:
.LBB21913:
.LBE21913:
.LBE21954:
.LBB21955:
.LBI21955:
.LBB21956:
.LBE21956:
.LBE21955:
.LBB21957:
.LBI21919:
.LBB21922:
.LBE21922:
.LBE21957:
.LBB21958:
.LBI21925:
.LBB21949:
	beq	.L10700
	mov	r0, r10
	bl	palWeightNow
.LVL10490:
	mov	r3, #0
	ldr	r1, [r4, #1468]
	add	r2, r4, #1472
	cmp	r1, #255
	vstr.32	s0, [r2, #8]
	vmov.f32	s15, s0
	strb	r3, [r4, #1477]
	bhi	.L10700
.LBB21927:
.LVL10491:
.LBB21928:
.LBI21928:
.LBB21929:
	vcmp.f32	s0, #0
.LBE21929:
.LBE21928:
	mov	r3, #12
.LBB21943:
.LBB21938:
	vmrs	APSR_nzcv, FPSCR
.LBE21938:
.LBE21943:
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldrb	r3, [r3, #204]	@ zero_extendqisi2
.LBB21944:
.LBB21939:
	bls	.L10902
.LVL10492:
.LBB21930:
.LBI21930:
.LBB21931:
	vldr.32	s14, .L10952
	vcmp.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10903
	vldr.32	s13, .L10952+4
	vldr.32	s14, .L10952+8
	vmla.f32	s14, s0, s13
	vcvt.u32.f32	s14, s14
	vstr.32	s14, [sp, #80]	@ int
	ldrb	r5, [sp, #80]	@ zero_extendqisi2
.LVL10493:
.LBE21931:
.LBE21930:
.LBE21939:
.LBE21944:
	cmp	r5, r3
	beq	.L10705
.LVL10494:
.L10733:
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldr	r0, [r3, #208]
	ldr	r2, [r8, #348]
	add	r0, r0, #30
	cmp	r0, r2
	addhi	r0, r2, #60
	strhi	r0, [r3, #212]
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	str	r2, [r3, #208]
	strb	r5, [r3, #204]
.L10700:
.LBE21927:
	add	r4, r4, #1472
	vldr.32	s15, [r4, #8]
.LVL10495:
.LBE21949:
.LBE21958:
.LBB21959:
.LBI21959:
.LBB21960:
	vcmp.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	bls	.L10707
.LVL10496:
.LBB21961:
.LBI21961:
.LBB21962:
	vldr.32	s14, .L10952
	vcmp.f32	s15, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10709
.LVL10497:
.L10705:
	vldr.32	s13, .L10952+4
	vldr.32	s14, .L10952+8
	vmla.f32	s14, s15, s13
.LBE21962:
.LBE21961:
.LBE21960:
.LBE21959:
	vcvt.u32.f32	s15, s14
.LVL10498:
	vmov	r3, s15	@ int
	lsl	r3, r3, #24
.LVL10499:
.L10734:
.LBB21963:
.LBI21963:
.LBB21964:
.LBE21964:
.LBE21963:
	ldr	r8, [sp, #68]
	add	r6, sp, #292
.LBB21966:
.LBB21965:
	str	r3, [sp, #284]
.LVL10500:
.LBE21965:
.LBE21966:
	ldmia	r8!, {r0, r1, r2, r3}
	stmia	r6!, {r0, r1, r2, r3}
	ldr	r3, [r8]
	add	r4, sp, #312
	str	r3, [r6]
.LVL10501:
.LBB21967:
.LBI21967:
.LBB21968:
	ldr	r3, .L10952+120
.LBE21968:
.LBE21967:
	add	r5, sp, #172
.LBB21970:
.LBB21969:
	str	r3, [sp, #292]
.LVL10502:
.LBE21969:
.LBE21970:
	ldmia	r5!, {r0, r1, r2, r3}
	stmia	r4!, {r0, r1, r2, r3}
	ldr	r3, [r5]
	add	ip, sp, #332
	add	lr, sp, #192
	str	r3, [r4]
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
.LBB21971:
.LBB21972:
.LBB21973:
.LBB21974:
	mov	r4, #1
.LBE21974:
.LBE21973:
.LBE21972:
.LBE21971:
	str	r3, [ip]
	ldr	r5, [sp, #100]
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL10503:
	mov	r3, r5
	ldr	lr, [r3, #580]	@ float
.LVL10504:
	add	r3, r3, #540
	ldrsb	r3, [r3]
.LVL10505:
.LBB21982:
.LBB21979:
	ldr	r2, .L10952+140
.LBB21977:
.LBB21975:
	ldr	ip, .L10952+136
.LBE21975:
.LBE21977:
.LBE21979:
.LBE21982:
	mov	r1, r7
	ldr	r6, [r5, #572]	@ float
	ldr	r7, [r5, #568]	@ float
.LVL10506:
	ldr	r5, [r5, #576]	@ float
.LVL10507:
.LBB21983:
.LBI21971:
.LBB21980:
.LBB21978:
.LBI21973:
.LBB21976:
	strb	r4, [ip, r3]
.LVL10508:
.LBE21976:
.LBE21978:
.LBE21980:
.LBE21983:
	mov	r0, #0
.LBB21984:
.LBB21981:
	add	r3, r2, r3, lsl #4
.LVL10509:
	str	r5, [r3, #4]	@ float
	str	r7, [r3, #12]	@ float
	str	r6, [r3, #8]	@ float
	str	lr, [r3]	@ float
.LVL10510:
.LBE21981:
.LBE21984:
	bl	C3D_TexBind
.LVL10511:
	mov	r0, r4
	ldr	r1, [sp, #72]
	bl	C3D_TexBind
.LVL10512:
.LBB21985:
	mov	r4, #0
	add	r5, sp, #272
.LVL10513:
.L10711:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10514:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10515:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL10516:
	bne	.L10711
.LBE21985:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10712
.LVL10517:
.LBB21986:
.LBI21986:
.LBB21987:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10712
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10930
.LVL10518:
.L10712:
.LBE21987:
.LBE21986:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10519:
.L10713:
.LBB21988:
	mov	r4, #0
.LVL10520:
	ldr	r5, [sp, #76]
.LVL10521:
.L10714:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10522:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10523:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL10524:
	bne	.L10714
.LVL10525:
.L10915:
.LBE21988:
	mov	r4, #0
	ldr	r3, .L10952+72
	ldr	r0, [fp, #3768]
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
	bl	C3D_BindProgram
.LVL10526:
	strb	r4, [r9, #3209]
.L10635:
.LBE21892:
.LBE21891:
	mov	r2, #1
	ldr	r3, [r9, #3512]
	strb	r2, [r9, #3540]
	cmp	r3, #0
	ldrge	r1, [r9, #3420]
	addge	r3, r3, r3, lsl #5
	addge	r3, r1, r3, lsl #3
	strb	r2, [r9, #3552]
	strbge	r2, [r3, #41]
.LBB21991:
.LBB21992:
	mov	r2, #1
	mov	r1, #0
.LBE21992:
.LBE21991:
	ldr	r3, [fp, #3604]
	ldr	r0, [sp, #100]
	str	r3, [fp, #3608]
	ldr	r3, [r0, #784]
	add	r3, r3, r2
	str	r3, [r0, #784]
.LVL10527:
.LBB21994:
.LBI21991:
.LBB21993:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
	ldr	r3, [fp, #3644]
	cmp	r0, r1
	str	r3, [fp, #3648]
	str	r2, [fp, #3660]
	strb	r2, [fp, #3664]
	strb	r1, [fp, #3772]
.LBE21993:
.LBE21994:
.LBB21995:
.LBB21420:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L10554
.LVL10528:
.L10585:
.LBE21420:
.LBE21995:
.LBB21996:
.LBB21421:
	mov	r2, #0
	mov	r3, #1
.LVL10529:
	ldrb	r1, [fp, #3630]	@ zero_extendqisi2
.LBE21421:
.LBE21996:
	str	r5, [fp, #3608]
.LVL10530:
.LBB21997:
.LBI21418:
.LBB21422:
	cmp	r1, r2
	str	r7, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L10554
.LVL10531:
.L10917:
.LBE21422:
.LBE21997:
.LBB21998:
.LBI21998:
.LBB21999:
	mov	ip, #0
	add	r2, fp, #3616
	strb	ip, [fp, #3832]
.LVL10532:
	ldrh	r2, [r2, #13]	@ unaligned
	add	r1, r0, #15936
	str	r2, [sp, #128]
	mov	r2, r1
	add	lr, r0, #28672
	ldr	r0, [fp, #3660]
.LVL10533:
	ldr	r2, [r2, #8]	@ unaligned
	str	r0, [sp, #108]
.LVL10534:
	ldrb	r0, [fp, #3664]	@ zero_extendqisi2
	str	r1, [sp, #116]
	str	r0, [sp, #120]
	ldrb	r0, [fp, #3772]	@ zero_extendqisi2
	add	r3, sp, #272
	str	r0, [sp, #124]
	ldr	r0, [r1]	@ unaligned
	ldr	r1, [r1, #4]	@ unaligned
	ldr	r4, [fp, #3836]
	ldr	r6, [fp, #3840]
	str	r3, [sp, #132]
	stmia	r3!, {r0, r1, r2}
.LVL10535:
	ldr	r3, [lr, #564]
	cmp	r4, #1
	str	lr, [sp, #100]
	str	r6, [sp, #96]
	str	r3, [sp, #112]
.LVL10536:
	bls	.L10556
.LBB22000:
.LVL10537:
	cmp	r6, ip
	beq	.L10558
	add	r8, r10, #16192
	add	r8, r8, #8
.LVL10538:
	str	r7, [sp, #80]
.LBB22001:
.LBB22002:
	mov	r6, ip
	mov	r7, r8
	mov	r9, r5
	add	r3, r10, #19200
.LVL10539:
	str	r3, [sp, #88]
	ldrb	r2, [r8, #16]	@ zero_extendqisi2
.LBB22003:
.LBB22004:
	add	r3, r10, #16384
.LBE22004:
.LBE22003:
.LBE22002:
.LBE22001:
	str	ip, [sp, #84]
.LBB22027:
.LBB22024:
.LBB22019:
.LBB22014:
	str	r3, [sp, #92]
	str	r4, [sp, #76]
.LVL10540:
.L10559:
.LBE22014:
.LBE22019:
	cmp	r2, r6
	bls	.L10931
.L10576:
	ldr	r0, [r8, #4]!
.LVL10541:
.LBB22020:
.LBI22003:
.LBB22015:
	ldrb	r1, [r0, #4]	@ zero_extendqisi2
	and	r1, r1, #15
.LVL10542:
	add	r3, r1, #15
	and	r3, r3, #15
	cmp	r3, #2
	bls	.L10913
	cmp	r1, #12
	beq	.L10913
	ands	r3, r1, #11
	bne	.L10909
	ldr	r5, [r0]
	cmp	r5, #0
	beq	.L10909
.LBE22015:
.LBE22020:
	ldr	ip, [fp, #3852]
.LBB22021:
.LBB22016:
	ldr	lr, [ip, #20]
	ldr	r2, [ip, #24]
	mul	lr, r2, lr
.LVL10543:
.LBB22005:
	cmp	lr, #0
	ble	.L10909
	ldr	r2, [ip, #28]
	b	.L10565
.L10953:
	.align	2
.L10952:
	.word	1065353216
	.word	1132396544
	.word	1056964608
	.word	gpuCmdBuf
	.word	gpuCmdBufOffset
	.word	gpuCmdBufSize
	.word	logged_.5
	.word	logged_.9
	.word	3651
	.word	-1030792151
	.word	logged_.8
	.word	.LC298
	.word	.LC306
	.word	.LC302
	.word	logged_.7
	.word	.LC297
	.word	921140
	.word	3892
	.word	__C3D_Context
	.word	921155
	.word	983295
	.word	-8355712
	.word	.LC293
	.word	.LC300
	.word	.LC305
	.word	.LC291
	.word	.LC292
	.word	.LC299
	.word	.LC304
	.word	.LC307
	.word	983055
	.word	196611
	.word	6227188
	.word	65540
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	-831624408
	.word	1315859240
	.word	.LC96
	.word	.LC294
	.word	.LC295
	.word	.LC296
	.word	.LC301
	.word	65537
	.word	5505108
	.word	15663343
.LVL10544:
.L10932:
	add	r3, r3, #1
.LVL10545:
	cmp	lr, r3
	add	r2, r2, #60
	beq	.L10909
.LVL10546:
.L10565:
	cmp	r0, r2
	bne	.L10932
.LBE22005:
.LVL10547:
	ldr	r2, [r10, #736]
.LBB22006:
	mov	r4, #0
.LBE22006:
	sub	r2, ip, r2
	ldr	ip, .L10952+36
	asr	r2, r2, #2
	mul	r2, ip, r2
.LVL10548:
.LBB22009:
	ldrh	ip, [r0, #8]
	ldrh	lr, [r0, #10]
.LVL10549:
	str	ip, [sp, #64]
	ldr	ip, [sp, #88]
	str	r0, [sp, #68]
	add	ip, ip, #68
	str	r5, [sp, #72]
	b	.L10568
.LVL10550:
.L10566:
	add	r4, r4, #1
.LVL10551:
	cmp	r4, #16
	add	ip, ip, #20
	beq	.L10933
.LVL10552:
.L10568:
.LBB22007:
.LBE22007:
.LBB22008:
	ldr	r0, [ip]
	cmp	r2, r0
	bne	.L10566
	ldr	r0, [ip, #4]
	cmp	r0, r3
	bne	.L10566
	ldr	r0, [ip, #8]
	cmp	r0, r1
	bne	.L10566
	ldrh	r0, [ip, #12]
	cmp	r0, lr
	bne	.L10566
	ldrh	r0, [ip, #14]
	ldr	r5, [sp, #64]
	cmp	r0, r5
	bne	.L10566
.LVL10553:
	add	r3, r4, r4, lsl #2
.LVL10554:
	add	r3, r10, r3, lsl #2
	add	r3, r3, #19200
	ldrb	ip, [r3, #84]	@ zero_extendqisi2
	b	.L10567
.LVL10555:
.L10909:
.LBE22008:
.LBE22009:
.LBE22016:
.LBE22021:
.LBE22024:
.LBE22027:
.LBE22000:
.LBB22030:
	ldr	r3, .L10952+40
	mov	r5, r9
	ldrb	r2, [r3]	@ zero_extendqisi2
	ldr	r4, [sp, #76]
	cmp	r2, #0
	ldr	r7, [sp, #80]
.LBE22030:
.LBB22031:
	bne	.L10558
	mov	r2, #1
	mov	r1, r4
	ldr	r0, .L10952+44
	strb	r2, [r3]
	bl	logWarn
.LVL10556:
.LBE22031:
	ldr	r3, [fp, #3840]
.LBB22032:
	ldr	r4, [fp, #3836]
.LBE22032:
	str	r3, [sp, #96]
.L10556:
.LBB22033:
.LVL10557:
	cmp	r4, #0
	beq	.L10583
.LVL10558:
.L10558:
	mov	r4, #0
	ldr	r2, [sp, #96]
.L10584:
.LVL10559:
	mov	r1, #0
	mov	r0, r10
	bl	addHoldDraw
.LVL10560:
	ldr	r3, [fp, #3836]
	add	r4, r4, #1
.LVL10561:
	cmp	r4, r3
.LBE22033:
	ldr	r2, [fp, #3840]
.LBB22034:
	bcc	.L10584
	str	r2, [sp, #96]
.LVL10562:
.L10583:
.LBE22034:
	mov	r0, r10
	ldr	r1, [sp, #96]
	ldr	r2, [fp, #3844]
	bl	addHoldDraw
.LVL10563:
	mov	r2, #0
	str	r2, [fp, #3836]
	str	r2, [fp, #3840]
	str	r2, [fp, #3844]
	ldr	r2, [sp, #104]
	ldr	r1, [sp, #112]
	str	r2, [fp, #3608]
	ldr	r2, [sp, #100]
	ldr	r3, [sp, #132]
	str	r5, [fp, #3604]
	str	r7, [fp, #3644]
	str	r1, [r2, #564]
	ldmia	r3!, {r0, r1, r2}
	ldr	r3, [sp, #116]
	add	ip, fp, #3616
	str	r0, [r3]	@ unaligned
	str	r1, [r3, #4]	@ unaligned
	str	r2, [r3, #8]	@ unaligned
	ldr	r3, [sp, #108]
	str	r3, [fp, #3660]
	ldr	r3, [sp, #120]
	strb	r3, [fp, #3664]
	ldr	r3, [sp, #124]
	strb	r3, [fp, #3772]
	ldr	r3, [sp, #128]
	strh	r3, [ip, #13]	@ unaligned
.LVL10564:
	b	.L10555
.LVL10565:
.L10919:
.LBE21999:
.LBE21998:
.LBB22053:
	mov	r2, #1
	ldr	r0, .L10952+48
	strb	r2, [r3]
	bl	logWarn
.LVL10566:
	b	.L10627
.L10918:
.LBE22053:
.LBB22054:
.LBB22055:
	vldr.32	s13, .L10952+144
	vldr.32	s12, .L10952+148
	vmov.f32	s11, s13
	vmov.f32	s10, s12
	ldr	r3, [sp, #104]
	ldr	r2, [fp, #3600]
	add	r3, r3, r3, lsl #1
	add	r1, r5, r5, lsl #1
	add	r3, r2, r3, lsl #3
	add	r2, r2, r1, lsl #3
.L10589:
.LVL10567:
.LBB22056:
.LBB22057:
	vldr.32	s14, [r3]
.LVL10568:
	vcmpe.f32	s14, s10
	vldr.32	s15, [r3, #4]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s14
	vmovle.f32	s10, s14
.LVL10569:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s12
	vmovle.f32	s11, s14
.LVL10570:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s15
	vmovle.f32	s12, s15
.LVL10571:
	vmrs	APSR_nzcv, FPSCR
.LBE22057:
	add	r3, r3, #24
.LVL10572:
	vmovle.f32	s13, s15
.LVL10573:
	cmp	r2, r3
	bne	.L10589
.LVL10574:
.LBE22056:
.LBB22058:
	ldr	r3, [fp, #3660]
.LVL10575:
	cmp	r3, #0
	beq	.L10590
.LVL10576:
	ldr	r2, [fp, #3648]
	cmp	r3, #1
	str	r2, [sp, #136]
.LVL10577:
	beq	.L10739
.LVL10578:
	ldr	r2, [fp, #3652]
	cmp	r3, #2
	str	r2, [sp, #140]
.LVL10579:
	beq	.L10740
.LVL10580:
	ldr	r3, [fp, #3656]
	mov	r1, #2
	str	r3, [sp, #144]
.LVL10581:
	mov	r3, #3
.LVL10582:
.L10591:
.LBE22058:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	streq	r3, [sp, #76]
	beq	.L10594
	add	r1, r1, #2
	str	r1, [sp, #76]
.L10592:
.LVL10583:
	add	r3, sp, r3, lsl #2
.LVL10584:
	str	r2, [r3, #136]
.LBB22059:
.LVL10585:
.L10594:
.LBB22060:
	vcvt.f64.f32	d7, s10
	vmov.f64	d10, d7
	vcvt.f64.f32	d7, s11
	vmov.f64	d9, d7
	vcvt.f64.f32	d7, s12
	vmov.f64	d11, d7
	vcvt.f64.f32	d7, s13
.LBE22060:
	mov	r7, #0
.LBB22106:
	vmov.f64	d8, d7
.LBB22061:
.LBB22062:
	add	r3, r10, #15808
	add	r3, r3, #56
	str	r3, [sp, #80]
	add	r3, sp, #136
	str	r3, [sp, #72]
	add	r3, sp, #152
	add	r6, sp, #272
	add	r9, r10, #16384
	str	r3, [sp, #68]
	str	fp, [sp, #88]
.LVL10586:
.L10623:
.LBE22062:
.LBE22061:
	ldr	r3, [sp, #72]
	ldr	r4, [r3], #4
	str	r3, [sp, #72]
.LVL10587:
.LBB22099:
.LBI22061:
.LBB22092:
	ldr	r3, [sp, #80]
	cmp	r4, r3
	beq	.L10595
.LVL10588:
.LBB22063:
	ldr	ip, [r10, #740]
	cmp	ip, #0
	movne	r2, #0
	ldrne	r3, [r10, #736]
	beq	.L10597
.LVL10589:
.L10607:
.LBB22064:
	ldrb	r1, [r3]	@ zero_extendqisi2
	cmp	r1, #0
	beq	.L10599
	ldr	r5, [r3, #28]
	cmp	r5, #0
	beq	.L10599
.LVL10590:
.LBB22065:
	ldr	lr, [r3, #20]
	ldr	r1, [r3, #24]
	mul	lr, r1, lr
	cmp	lr, #0
	movgt	r0, #0
	ble	.L10599
.LVL10591:
.L10603:
.LBB22066:
.LBE22066:
.LBB22067:
	cmp	r4, r5
	ldr	r1, [r5, #52]
	beq	.L10601
	cmp	r4, r1
	beq	.L10743
.LBE22067:
	add	r0, r0, #1
.LVL10592:
	cmp	r0, lr
	add	r5, r5, #60
.LVL10593:
	bne	.L10603
.LVL10594:
.L10599:
.LBE22065:
.LBE22064:
	add	r2, r2, #1
.LVL10595:
	cmp	r2, ip
	add	r3, r3, #100
.LVL10596:
	bne	.L10607
.LVL10597:
.L10597:
.LBE22063:
.LBB22074:
	ldr	r3, [sp, #100]
	ldr	r3, [r3, #464]
	cmp	r3, #0
	beq	.L10608
	mov	r2, #0
	ldr	r1, [r3, #-16]
	sub	r3, r3, #4
.LBB22075:
.LBB22076:
.LVL10598:
.LBE22076:
.LBE22075:
	cmp	r1, r2
	ble	.L10608
.L10615:
.LBB22082:
	ldr	r5, [r3, #4]!
.LVL10599:
.LBB22077:
	add	ip, r5, #28
	cmp	r4, ip
	add	r0, r5, #52
	beq	.L10746
.LVL10600:
.LBE22077:
.LBE22082:
.LBB22083:
.LBB22078:
	cmp	r4, r0
	beq	.L10934
.LBE22078:
.LBE22083:
	add	r2, r2, #1
.LVL10601:
.LBB22084:
.LBB22079:
.LBE22079:
.LBE22084:
	cmp	r1, r2
	bgt	.L10615
.LVL10602:
.L10608:
.LBE22074:
.LBB22087:
	ldr	r1, [r9, #3424]
	cmp	r1, #0
	beq	.L10619
	ldr	r2, [r9, #3420]
	mov	r3, #0
	add	r2, r2, #12
	b	.L10618
.LVL10603:
.L10616:
	add	r3, r3, #1
.LVL10604:
	cmp	r3, r1
	add	r2, r2, #264
	beq	.L10619
.LVL10605:
.L10618:
	cmp	r4, r2
	bne	.L10616
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L10952+52
	bl	snprintf
.LVL10606:
.L10617:
.LBE22087:
.LBE22092:
.LBE22099:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10607:
	mov	r2, #40
	mov	r5, r0
.LVL10608:
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10609:
	bl	memset
.LVL10610:
	b	.L10598
.LVL10611:
.L10913:
.LBE22106:
.LBE22059:
.LBE22055:
.LBE22054:
.LBB22122:
.LBB22052:
.LBB22035:
.LBB22028:
.LBB22025:
	add	r6, r6, #1
.LVL10612:
	cmp	r2, r6
	bhi	.L10576
.L10931:
.LBE22025:
.LBE22028:
	ldr	r3, [sp, #84]
	ldr	r2, [sp, #96]
	add	r3, r3, #1
	cmp	r3, r2
	str	r3, [sp, #84]
.LVL10613:
	beq	.L10577
	add	r7, r7, #24
	mov	r8, r7
.LBB22029:
.LBB22026:
	mov	r6, #0
.LVL10614:
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	b	.L10559
.LVL10615:
.L10933:
.LBB22022:
.LBB22017:
	ldr	ip, [sp, #64]
	cmp	r1, #0
	mul	lr, ip, lr
	ldr	r0, [sp, #68]
	ldr	r5, [sp, #72]
.LVL10616:
	beq	.L10569
.LVL10617:
.LBB22010:
.LBB22011:
	cmp	lr, #0
	movne	r4, #0
.LVL10618:
	subne	r5, r5, #2
	strne	r8, [sp, #64]
	beq	.L10571
.LVL10619:
.L10575:
	ldrh	ip, [r5, #2]!
	add	r4, r4, #1
.LVL10620:
	add	ip, ip, #1
	tst	ip, #14
	moveq	ip, #1
	movne	ip, #0
.LVL10621:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L10575
.LVL10622:
.L10912:
	ldr	r8, [sp, #64]
.LVL10623:
.L10573:
.LBE22011:
.LBE22010:
	ldr	r5, [sp, #92]
	ldr	lr, [r5, #3204]
.LVL10624:
	add	r4, lr, #1
	and	lr, lr, #15
.LVL10625:
	add	lr, lr, lr, lsl #2
.LVL10626:
	add	lr, r10, lr, lsl #2
	str	r4, [r5, #3204]
.LVL10627:
	add	lr, lr, #19200
	ldrh	r4, [r0, #10]
.LVL10628:
	ldrh	r0, [r0, #8]
	strd	r2, [lr, #68]
.LVL10629:
	str	r1, [lr, #76]
	strh	r4, [lr, #80]	@ movhi
	strh	r0, [lr, #82]	@ movhi
	strb	ip, [lr, #84]
.LVL10630:
.L10567:
.LBE22017:
.LBE22022:
	cmp	ip, #0
	beq	.L10909
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	add	r6, r6, #1
.LVL10631:
	b	.L10559
.LVL10632:
.L10569:
.LBB22023:
.LBB22018:
.LBB22012:
.LBB22013:
	cmp	lr, #0
	movne	r4, r1
.LVL10633:
	subne	r5, r5, #4
	strne	r8, [sp, #64]
	beq	.L10571
.LVL10634:
.L10574:
	ldr	ip, [r5, #4]!
	add	r4, r4, #1
.LVL10635:
	add	ip, ip, #1
	tst	ip, #254
	moveq	ip, #1
	movne	ip, #0
.LVL10636:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L10574
	b	.L10912
.LVL10637:
.L10571:
.LBE22013:
.LBE22012:
	mov	ip, #1
	b	.L10573
.LVL10638:
.L10577:
.LBE22018:
.LBE22023:
.LBE22026:
.LBE22029:
.LBE22035:
.LBB22036:
	ldr	r2, .L10952+56
	mov	r5, r9
	ldrb	r3, [r2]	@ zero_extendqisi2
.LVL10639:
	ldr	r4, [sp, #76]
	cmp	r3, #0
	ldr	r7, [sp, #80]
.LBE22036:
.LVL10640:
.LBB22037:
	bne	.L10582
	b	.L10935
.LVL10641:
.L10936:
.LBE22037:
.LBB22038:
.LBB22039:
	bl	C3D_GetTexEnv
.LVL10642:
	mov	r3, #4
	mov	r2, #2
	mov	r6, r3
.LVL10643:
.L10580:
.LBB22040:
.LBI22040:
.LBB22041:
	strh	r2, [r0, #16]	@ movhi
.LVL10644:
.LBE22041:
.LBE22040:
	mov	r1, #0
	mov	r0, r10
	ldr	r2, [fp, #3840]
	strb	r3, [fp, #3833]
	bl	addHoldDraw
.LVL10645:
.LBE22039:
	subs	r4, r4, r6
.LVL10646:
	beq	.L10578
.LVL10647:
.L10582:
.LBB22046:
	cmp	r4, #3
	mov	r0, #0
	bhi	.L10936
.LVL10648:
	cmp	r4, #1
	beq	.L10937
	bl	C3D_GetTexEnv
.LVL10649:
	mov	r3, #2
	mov	r2, #1
	mov	r6, r3
	b	.L10580
.L10937:
.LVL10650:
	bl	C3D_GetTexEnv
.LVL10651:
.LBB22044:
.LBB22042:
	mov	r1, #0
.LBE22042:
.LBE22044:
	ldr	r2, [fp, #3840]
.LBB22045:
.LBB22043:
	strh	r1, [r0, #16]	@ movhi
.LVL10652:
.LBE22043:
.LBE22045:
	mov	r0, r10
	strb	r4, [fp, #3833]
	bl	addHoldDraw
.LVL10653:
.LBE22046:
.L10578:
.LBE22038:
	mov	r0, #0
	bl	C3D_GetTexEnv
.LVL10654:
.LBB22047:
.LBI22047:
.LBB22048:
	mov	r3, #0
	strh	r3, [r0, #16]	@ movhi
.LVL10655:
.LBE22048:
.LBE22047:
	mov	r3, #1
	strb	r3, [fp, #3833]
	ldr	r3, [fp, #3840]
	str	r3, [sp, #96]
	b	.L10583
.LVL10656:
.L10935:
.LBB22049:
	mov	r3, #1
	mov	r1, r4
	ldr	r0, .L10952+60
	strb	r3, [r2]
	bl	logWarn
.LVL10657:
.LBE22049:
.LBB22050:
	ldr	r4, [fp, #3836]
.LBE22050:
.LBB22051:
.LVL10658:
	cmp	r4, #0
	bne	.L10582
	b	.L10578
.LVL10659:
.L10922:
.LBE22051:
.LBE22052:
.LBE22122:
.LBB22123:
.LBI21439:
.LBB21711:
	add	r8, sp, #272
.LBB21441:
	mov	r4, r0
.LBE21441:
	mov	r5, r8
.LBB21454:
.LBB21442:
.LBB21443:
	mov	r6, r0
.LBE21443:
.LBE21442:
.LBE21454:
	ldr	r2, [fp, #3644]
	add	r7, sp, #152
.LBB21455:
.LBB21456:
	ldr	r3, [r2, #12]
.LBE21456:
.LBE21455:
	str	r2, [sp, #72]
.LVL10660:
.LBB21458:
.LBI21455:
.LBB21457:
	bic	r3, r3, #6
	str	r3, [r2, #12]
.LVL10661:
.LBE21457:
.LBE21458:
	ldr	r3, [sp, #100]
.LBB21459:
.LBB21449:
.LBB21444:
	str	r7, [sp, #76]
.LBE21444:
.LBE21449:
.LBE21459:
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	str	r3, [sp, #68]
.LVL10662:
.LBB21460:
.L10637:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10663:
	mov	lr, r7
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r5, r5, #20
	str	r3, [lr]
.LBB21450:
.LBI21442:
.LBB21445:
	ldr	r3, .L10952+120
.LBE21445:
.LBE21450:
	add	r4, r4, #1
.LVL10664:
.LBB21451:
.LBB21446:
	str	r3, [r5, #-20]
	mvn	r3, #0
.LBE21446:
.LBE21451:
	cmp	r4, #6
.LBB21452:
.LBB21447:
	stmdb	r5, {r3, r6}
.LBE21447:
.LBE21452:
	add	r7, r7, #20
.LBB21453:
.LBB21448:
	str	r6, [r5, #-16]
	str	r6, [r5, #-12]
.LBE21448:
.LBE21453:
.LVL10665:
	bne	.L10637
.LBE21460:
	ldr	r3, [sp, #68]
	ldr	r7, [sp, #76]
	cmp	r3, #2
	beq	.L10938
.LVL10666:
.LBB21461:
.LBI21461:
.LBB21462:
.LBI21462:
.LBB21463:
.LBE21463:
.LBE21462:
.LBB21467:
.LBI21467:
.LBB21468:
.LBE21468:
.LBE21467:
.LBB21470:
.LBI21470:
.LBB21471:
.LBE21471:
.LBE21470:
.LBB21474:
.LBI21474:
.LBB21475:
.LBE21475:
.LBE21474:
.LBE21461:
.LBB21486:
.LBI21486:
.LBB21487:
.LBI21487:
.LBB21488:
.LBE21488:
.LBE21487:
.LBB21492:
.LBI21492:
.LBB21493:
.LBE21493:
.LBE21492:
.LBB21495:
.LBI21495:
.LBB21496:
.LBE21496:
.LBE21495:
.LBB21498:
.LBI21498:
.LBB21499:
.LBE21499:
.LBE21498:
.LBE21486:
.LBB21509:
.LBI21509:
.LBB21510:
.LBI21510:
.LBB21511:
.LBE21511:
.LBE21510:
.LBB21514:
.LBI21514:
.LBB21515:
.LBE21515:
.LBE21514:
.LBB21517:
.LBI21517:
.LBB21518:
.LBE21518:
.LBE21517:
.LBB21520:
.LBI21520:
.LBB21521:
.LBE21521:
.LBE21520:
.LBE21509:
.LBB21528:
.LBI21528:
.LBB21529:
.LBI21529:
.LBB21530:
.LBE21530:
.LBE21529:
.LBB21533:
.LBI21533:
.LBB21534:
.LBE21534:
.LBE21533:
.LBB21536:
.LBI21536:
.LBB21537:
.LBE21537:
.LBE21536:
.LBB21539:
.LBI21539:
.LBB21540:
.LBE21540:
.LBE21539:
.LBE21528:
.LBB21547:
.LBI21547:
.LBB21548:
.LBE21548:
.LBE21547:
.LBB21552:
.LBB21502:
.LBB21489:
	mvn	r3, #0
.LBE21489:
.LBE21502:
.LBE21552:
.LBB21553:
.LBB21478:
.LBB21464:
	mov	r1, #16
.LBE21464:
.LBE21478:
.LBE21553:
.LBB21554:
.LBB21549:
	mov	r0, #223
.LBE21549:
.LBE21554:
.LBB21555:
.LBB21503:
.LBB21490:
	str	r3, [sp, #304]
.LBE21490:
.LBE21503:
.LBE21555:
.LBB21556:
.LBB21542:
.LBB21531:
	str	r3, [sp, #344]
.LBE21531:
.LBE21542:
.LBE21556:
.LBB21557:
.LBB21479:
.LBB21472:
	mov	r2, #4
.LBE21472:
.LBE21479:
.LBE21557:
.LBB21558:
.LBB21504:
.LBB21500:
	mov	r3, #2
.LBE21500:
.LBE21504:
.LBE21558:
.LBB21559:
.LBB21550:
	add	ip, sp, #352
.LVL10667:
.LBE21550:
.LBE21559:
.LBB21560:
.LBB21480:
.LBB21465:
	str	r6, [sp, #288]
.LBE21465:
.LBE21480:
.LBE21560:
.LBB21561:
.LBB21505:
.LBB21491:
	str	r6, [sp, #296]
.LBE21491:
.LBE21505:
.LBB21506:
.LBB21497:
	str	r4, [sp, #300]
.LBE21497:
.LBE21506:
.LBE21561:
.LBB21562:
.LBB21543:
.LBB21538:
	str	r4, [sp, #340]
.LBE21538:
.LBE21543:
.LBE21562:
.LBB21563:
.LBB21523:
.LBB21512:
	str	r6, [sp, #328]
.LBE21512:
.LBE21523:
.LBE21563:
.LBB21564:
.LBB21544:
.LBB21532:
	str	r6, [sp, #336]
.LBE21532:
.LBE21544:
.LBE21564:
.LBB21565:
.LBB21551:
	strh	r0, [ip]	@ movhi
.LVL10668:
.LBE21551:
.LBE21565:
.LBB21566:
.LBI21566:
.LBB21567:
.LBE21567:
.LBE21566:
.LBB21569:
.LBB21481:
.LBB21466:
	str	r1, [sp, #276]
.LBE21466:
.LBE21481:
.LBE21569:
.LBB21570:
.LBB21524:
.LBB21513:
	str	r1, [sp, #316]
.LBE21513:
.LBE21524:
.LBE21570:
.LBB21571:
.LBB21572:
	add	r1, sp, #380
.LBE21572:
.LBE21571:
.LBB21575:
.LBB21482:
.LBB21473:
	str	r2, [sp, #280]
.LBE21473:
.LBE21482:
.LBE21575:
.LBB21576:
.LBB21507:
.LBB21501:
	str	r3, [sp, #308]
.LBE21501:
.LBE21507:
.LBE21576:
.LBB21577:
.LBB21525:
.LBB21519:
	str	r2, [sp, #320]
.LBE21519:
.LBE21525:
.LBE21577:
.LBB21578:
.LBB21573:
	strh	r2, [r1]	@ movhi
.LBE21573:
.LBE21578:
.LBB21579:
.LBB21580:
	add	r2, sp, #368
.LBE21580:
.LBE21579:
.LBB21583:
.LBB21545:
.LBB21541:
	str	r3, [sp, #348]
.LBE21541:
.LBE21545:
.LBE21583:
.LBB21584:
.LBB21581:
	strh	r3, [r2]	@ movhi
.LBE21581:
.LBE21584:
.LBB21585:
.LBB21568:
	mov	r3, #1
	add	r2, sp, #360
	strh	r3, [r2]	@ movhi
.LVL10669:
.LBE21568:
.LBE21585:
.LBB21586:
.LBI21579:
.LBB21582:
.LBE21582:
.LBE21586:
.LBB21587:
.LBI21587:
.LBB21588:
.LBE21588:
.LBE21587:
.LBB21591:
.LBB21483:
.LBB21476:
	ldr	r3, .L10952+84
.LBE21476:
.LBE21483:
.LBE21591:
.LBB21592:
.LBB21589:
	add	r2, sp, #372
.LVL10670:
.LBE21589:
.LBE21592:
.LBB21593:
.LBB21484:
.LBB21477:
	str	r3, [sp, #284]
.LBE21477:
.LBE21484:
.LBE21593:
.LBB21594:
.LBB21526:
.LBB21522:
	str	r3, [sp, #324]
.LBE21522:
.LBE21526:
.LBE21594:
.LBB21595:
.LBB21508:
.LBB21494:
	ldr	r3, .L10952+80
	str	r3, [sp, #292]
.LBE21494:
.LBE21508:
.LBE21595:
.LBB21596:
.LBB21546:
.LBB21535:
	str	r3, [sp, #332]
.LBE21535:
.LBE21546:
.LBE21596:
.LBB21597:
.LBB21485:
.LBB21469:
	ldr	r3, .L10952+64
	str	r3, [sp, #272]
.LBE21469:
.LBE21485:
.LBE21597:
.LBB21598:
.LBB21527:
.LBB21516:
	add	r3, r3, #32
	str	r3, [sp, #312]
.LBE21516:
.LBE21527:
.LBE21598:
.LBB21599:
.LBB21590:
	ldr	r3, .L10952+68
	strh	r3, [r2]	@ movhi
.LVL10671:
.LBE21590:
.LBE21599:
.LBB21600:
.LBI21571:
.LBB21574:
.L10639:
.LBE21574:
.LBE21600:
	ldr	r5, [sp, #100]
.LBB21601:
.LBB21602:
.LBB21603:
.LBB21604:
	mov	r4, #1
.LBE21604:
.LBE21603:
.LBE21602:
.LBE21601:
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL10672:
	mov	r3, r5
	vldr.32	s13, [r5, #656]
	vldr.32	s14, [r5, #660]
	vldr.32	s15, [r5, #664]
	vldr.32	s11, [r5, #668]
.LVL10673:
	vldr.32	s12, [r5, #672]
	ldr	lr, [r3, #684]	@ float
	add	r3, r3, #540
	ldrsb	r2, [r3]
.LVL10674:
.LBB21616:
.LBI21601:
.LBB21611:
.LBB21608:
.LBI21603:
.LBB21605:
.LBE21605:
.LBE21608:
	ldr	r1, .L10952+140
.LBE21611:
.LBE21616:
	ldrsb	r3, [r3, #1]
.LBB21617:
.LBB21612:
.LBB21609:
.LBB21606:
	ldr	ip, .L10952+136
.LBE21606:
.LBE21609:
.LBE21612:
.LBE21617:
	ldr	r6, [r5, #676]	@ float
	ldr	r5, [r5, #680]	@ float
.LBB21618:
.LBB21613:
.LBB21610:
.LBB21607:
	strb	r4, [ip, r2]
.LVL10675:
.LBE21607:
.LBE21610:
.LBE21613:
.LBE21618:
	mov	r0, #0
.LBB21619:
.LBB21614:
	add	r2, r1, r2, lsl #4
.LVL10676:
.LBE21614:
.LBE21619:
.LBB21620:
.LBB21621:
.LBB21622:
.LBB21623:
	strb	r4, [ip, r3]
.LBE21623:
.LBE21622:
	add	r3, r1, r3, lsl #4
.LBE21621:
.LBE21620:
	ldr	r1, [sp, #72]
.LBB21627:
.LBB21615:
	vstr.32	s13, [r2, #12]
	vstr.32	s14, [r2, #8]
	vstr.32	s15, [r2, #4]
	vstr.32	s11, [r2]
.LVL10677:
.LBE21615:
.LBE21627:
.LBB21628:
.LBI21620:
.LBB21626:
.LBB21625:
.LBI21622:
.LBB21624:
.LBE21624:
.LBE21625:
	vstr.32	s12, [r3, #12]
	str	r6, [r3, #8]	@ float
	str	r5, [r3, #4]	@ float
	str	lr, [r3]	@ float
.LVL10678:
.LBE21626:
.LBE21628:
	bl	C3D_TexBind
.LVL10679:
	ldr	r3, [sp, #68]
	mov	r0, r4
	cmp	r3, #2
	beq	.L10939
	ldr	r4, [sp, #72]
	mov	r1, r4
	bl	C3D_TexBind
.LVL10680:
	mov	r1, r4
	mov	r0, #2
	bl	C3D_TexBind
.LVL10681:
.L10641:
.LBB21629:
	mov	r4, #0
.LVL10682:
.L10642:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10683:
	mov	lr, r8
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10684:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r8, r8, #20
	str	r3, [ip]
.LVL10685:
	bne	.L10642
.LBE21629:
	ldr	r3, [sp, #68]
	cmp	r3, #2
	beq	.L10643
	mov	r1, #2
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10686:
	mov	r0, r10
	ldr	r1, [fp, #3608]
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10687:
	add	r3, r10, #20480
	mov	r0, #3
	ldrb	r1, [r3, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10688:
.L10644:
.LBB21630:
	mov	r4, #0
.LVL10689:
.L10645:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10690:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10691:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10692:
	bne	.L10645
.LVL10693:
.L10914:
.LBE21630:
.LBE21711:
.LBE22123:
.LBB22124:
.LBB21886:
.LBB21716:
	mov	r4, #0
	ldr	r3, .L10952+72
.LBE21716:
	ldr	r0, [fp, #3768]
.LBB21717:
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10694:
	str	r4, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10695:
.LBE21717:
	bl	C3D_BindProgram
.LVL10696:
	strb	r4, [r9, #3209]
.LVL10697:
	b	.L10635
.L10924:
.LBE21886:
.LBE22124:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	mov	r0, r10
	cmp	r3, #26
	ldr	r1, [sp, #64]
	beq	.L10940
.LVL10698:
	cmp	r3, #27
	beq	.L10941
	bl	drawProphecyBatch
.LVL10699:
	b	.L10635
.LVL10700:
.L10938:
.LBB22125:
.LBB21712:
.LBB21631:
.LBI21631:
.LBB21632:
.LBI21632:
.LBB21633:
.LBE21633:
.LBE21632:
.LBB21636:
.LBI21636:
.LBB21637:
.LBE21637:
.LBE21636:
.LBB21640:
.LBI21640:
.LBB21641:
.LBE21641:
.LBE21640:
.LBB21643:
.LBI21643:
.LBB21644:
.LBE21644:
.LBE21643:
.LBE21631:
.LBB21654:
.LBI21654:
.LBB21655:
.LBI21655:
.LBB21656:
.LBE21656:
.LBE21655:
.LBB21659:
.LBI21659:
.LBB21660:
.LBE21660:
.LBE21659:
.LBB21663:
.LBI21663:
.LBB21664:
.LBE21664:
.LBE21663:
.LBB21666:
.LBI21666:
.LBB21667:
.LBE21667:
.LBE21666:
.LBB21670:
.LBB21657:
	mvn	r3, #0
	str	r3, [sp, #304]
.LBE21657:
.LBE21670:
.LBB21671:
.LBB21668:
	ldr	r3, [sp, #68]
.LBE21668:
.LBE21671:
.LBE21654:
.LBB21677:
.LBB21678:
	add	r2, sp, #328
.LBE21678:
.LBE21677:
.LBB21681:
.LBB21672:
.LBB21665:
	str	r4, [sp, #300]
.LBE21665:
.LBE21672:
.LBB21673:
.LBB21669:
	str	r3, [sp, #308]
.LVL10701:
.LBE21669:
.LBE21673:
.LBE21681:
.LBB21682:
.LBI21677:
.LBB21679:
.LBE21679:
.LBE21682:
.LBB21683:
.LBB21647:
.LBB21634:
	str	r6, [sp, #288]
.LBE21634:
.LBE21647:
.LBE21683:
.LBB21684:
.LBB21674:
.LBB21658:
	str	r6, [sp, #296]
.LBE21658:
.LBE21674:
.LBE21684:
.LBB21685:
.LBB21680:
	strh	r3, [r2]	@ movhi
.LVL10702:
.LBE21680:
.LBE21685:
.LBB21686:
.LBI21686:
.LBB21687:
.LBE21687:
.LBE21686:
.LBB21689:
.LBB21648:
.LBB21642:
	mov	r3, #4
	str	r3, [sp, #280]
.LBE21642:
.LBE21648:
.LBB21649:
.LBB21635:
	mov	r3, #16
	str	r3, [sp, #276]
.LBE21635:
.LBE21649:
.LBE21689:
.LBB21690:
.LBB21688:
	mov	r3, #3
	add	r2, sp, #332
.LVL10703:
	strh	r3, [r2]	@ movhi
.LVL10704:
.LBE21688:
.LBE21690:
.LBB21691:
.LBI21691:
.LBB21692:
.LBE21692:
.LBE21691:
.LBB21695:
.LBB21696:
	mov	r3, #1
	add	r2, sp, #348
.LVL10705:
	strh	r3, [r2, #2]	@ movhi
.LBE21696:
.LBE21695:
.LBB21699:
.LBB21693:
	ldr	r3, [sp, #336]
.LBE21693:
.LBE21699:
	ldr	r4, [sp, #100]
.LVL10706:
.LBB21700:
.LBB21694:
	bic	r3, r3, #16711680
	bic	r3, r3, #53248
	orr	r3, r3, #8192
	str	r3, [sp, #336]
.LVL10707:
.LBE21694:
.LBE21700:
.LBB21701:
.LBI21695:
.LBB21697:
.LBE21697:
.LBE21701:
.LBB21702:
.LBB21650:
.LBB21638:
	ldr	r3, .L10952+76
.LBE21638:
.LBE21650:
.LBE21702:
	ldr	ip, [sp, #72]
.LBB21703:
.LBB21651:
.LBB21639:
	str	r3, [sp, #272]
.LBE21639:
.LBE21651:
.LBE21703:
.LBB21704:
.LBB21675:
.LBB21661:
	ldr	r3, .L10952+80
.LBE21661:
.LBE21675:
.LBE21704:
	add	lr, r4, #632
.LBB21705:
.LBB21676:
.LBB21662:
	str	r3, [sp, #292]
.LBE21662:
.LBE21676:
.LBE21705:
.LBB21706:
.LBB21652:
.LBB21645:
	ldr	r3, .L10952+84
.LBE21645:
.LBE21652:
.LBE21706:
.LBB21707:
.LBB21698:
	add	r2, r2, #2
.LBE21698:
.LBE21707:
.LBB21708:
.LBB21653:
.LBB21646:
	str	r3, [sp, #284]
.LBE21646:
.LBE21653:
.LBE21708:
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
.LVL10708:
	ldm	ip, {r0, r1}
	stm	lr, {r0, r1}
.LVL10709:
.LBB21709:
.LBI21709:
.LBB21710:
	ldr	r3, [r4, #644]
	orr	r3, r3, #6
	str	r3, [r4, #644]
.LVL10710:
	b	.L10639
.LVL10711:
.L10743:
.LBE21710:
.LBE21709:
.LBE21712:
.LBE22125:
.LBB22126:
.LBB22117:
.LBB22112:
.LBB22107:
.LBB22100:
.LBB22093:
.LBB22088:
.LBB22072:
.LBB22070:
.LBB22068:
	ldr	r3, .L10952+100
.LVL10712:
.L10602:
	ldrb	ip, [r5, #41]	@ zero_extendqisi2
	ldr	lr, .L10952+152
	cmp	ip, #0
	ldr	r1, .L10952+88
	movne	r1, lr
	ldr	ip, [r5, #24]
	str	r0, [sp, #4]
	str	r2, [sp]
	str	r1, [sp, #8]
	mov	r0, r6
.LVL10713:
	mov	r1, #160
	ldr	r2, .L10952+92
.LVL10714:
	str	ip, [sp, #12]
	bl	snprintf
.LVL10715:
	ldr	fp, [r5, #56]
.LVL10716:
.L10605:
.LBE22068:
.LBE22070:
.LBE22072:
.LBE22088:
.LBE22093:
.LBE22100:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10717:
	mov	r5, r0
.LVL10718:
	mov	r2, #40
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10719:
	bl	memset
.LVL10720:
	cmp	fp, #0
	cmpne	r5, fp
	bne	.L10942
.LVL10721:
.L10598:
	ldr	r3, [sp, #68]
	str	r5, [sp, #56]
	str	r3, [sp, #60]
	ldrh	r3, [r4, #8]
	ldr	r0, .L10952+96
	str	r3, [sp, #52]
	ldrh	r3, [r4, #10]
	str	r3, [sp, #48]
	ldrb	r3, [r4, #4]	@ zero_extendqisi2
	and	r3, r3, #15
	str	r3, [sp, #44]
	ldr	r3, [r4]
	vstr.64	d8, [sp, #24]
	vstr.64	d11, [sp, #16]
	vstr.64	d9, [sp, #8]
	vstr.64	d10, [sp]
	str	r3, [sp, #40]
	str	r7, [sp, #32]
	str	r6, [sp, #36]
	ldr	r3, [sp, #64]
	ldr	r2, [r9, #3512]
	ldr	r1, [r8, #348]
	bl	logInfo
.LVL10722:
.LBE22107:
	ldr	r3, [sp, #76]
	add	r7, r7, #1
.LVL10723:
	cmp	r7, r3
	bne	.L10623
	ldr	fp, [sp, #88]
	b	.L10588
.LVL10724:
.L10601:
.LBB22108:
.LBB22101:
.LBB22094:
.LBB22089:
.LBB22073:
.LBB22071:
.LBB22069:
	ldr	ip, .L10952+100
	cmp	r4, r1
	ldr	r3, .L10952+104
.LVL10725:
	moveq	r3, ip
	b	.L10602
.LVL10726:
.L10595:
.LBE22069:
.LBE22071:
.LBE22073:
.LBE22089:
	ldr	r3, .L10952+108
.LBE22094:
.LBE22101:
	mov	r2, #40
.LBB22102:
.LBB22095:
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
.LVL10727:
.LBE22095:
.LBE22102:
	ldr	r0, [sp, #68]
	mov	r1, #0
	bl	memset
.LVL10728:
	mov	r5, #0
	b	.L10598
.LVL10729:
.L10942:
	mov	r3, fp
	mov	r1, #40
	ldr	r2, .L10952+112
	ldr	r0, [sp, #68]
	bl	snprintf
.LVL10730:
	b	.L10598
.LVL10731:
.L10921:
.LBE22108:
.LBE22112:
.LBE22117:
.LBE22126:
.LBB22127:
.LBB21438:
.LBB21430:
	mov	r0, #1
	ldr	r2, [r5]
	strb	r0, [r3]
	ldr	r1, [r4]
	ldr	r0, .L10952+116
	bl	logWarn
.LVL10732:
	b	.L10634
.L10920:
.LBE21430:
	mov	r0, #16384
	bl	CtrGpu_canWrapCommandBuffer
.LVL10733:
	cmp	r0, #0
	beq	.L10630
	mov	r0, r10
	bl	flushVertexCache
.LVL10734:
.LBB21431:
.LBI21431:
.LBB21432:
	mov	r3, #0
	str	r3, [r9, #3544]
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10631
	mov	r1, #1
	mov	r0, r10
	bl	reserveGxCommands.part.0.constprop.0
.LVL10735:
.L10631:
.LBE21432:
.LBE21431:
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	bls	.L10625
	mov	r0, #0
	bl	C3D_FrameSplit
.LVL10736:
	bl	CtrGpu_wrapCommandBuffer
.LVL10737:
	mov	r1, #0
	ldr	r2, [sp, #100]
	ldr	r3, [r2, #792]
	add	r3, r3, #1
	str	r3, [r2, #792]
.LBB21433:
	ldr	r3, [r9, #3424]
.LBE21433:
	strb	r1, [r9, #3540]
.LBB21434:
	cmp	r3, r1
.LBE21434:
	strb	r1, [r9, #3552]
.LBB21435:
.LVL10738:
	beq	.L10632
	ldr	r2, [r9, #3420]
	add	r3, r3, r3, lsl #5
	add	r3, r2, r3, lsl #3
.LVL10739:
.L10633:
	strb	r1, [r2, #41]
	add	r2, r2, #264
	cmp	r3, r2
	bne	.L10633
.L10632:
.LBE21435:
.LVL10740:
.LBB21436:
.LBI21436:
.LBB21437:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10625
	mov	r0, r10
	bl	applyAllState
.LVL10741:
	b	.L10625
.LVL10742:
.L10923:
.LBE21437:
.LBE21436:
.LBE21438:
.LBE22127:
.LBB22128:
.LBI21714:
.LBB21887:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10743:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
	add	r0, r10, #15808
	lsrne	r3, r3, #5
.LVL10744:
.LBB21718:
.LBI21718:
.LBB21719:
.LBE21719:
.LBE21718:
	add	r0, r0, #56
.LBB21724:
.LBB21720:
	cmp	r1, r0
	moveq	r2, #0
	andne	r2, r3, #1
	add	r7, sp, #272
.LBE21720:
.LBE21724:
.LBB21725:
	mov	r5, #0
.LBE21725:
.LBB21738:
.LBB21739:
	mov	r4, r7
.LBE21739:
.LBE21738:
.LBB21741:
.LBB21721:
	ldr	lr, [r1, #12]
	rsb	r2, r2, #0
	bic	lr, lr, #6
	and	r2, r2, #6
.LBE21721:
.LBE21741:
	ldr	ip, [r8, #2324]
.LBB21742:
.LBB21722:
	orr	r2, r2, lr
.LBE21722:
.LBE21742:
	ldr	r0, [r8, #2328]
.LBB21743:
.LBB21723:
	str	r2, [r1, #12]
.LVL10745:
.LBE21723:
.LBE21743:
.LBB21744:
.LBI21744:
.LBB21745:
	ldr	r2, [ip, #12]
	rsb	r3, r3, #0
.LVL10746:
	and	r3, r3, #6
.LVL10747:
	bic	r2, r2, #6
	orr	r2, r2, r3
	str	r2, [ip, #12]
.LVL10748:
.LBE21745:
.LBE21744:
.LBB21746:
.LBI21738:
.LBB21740:
	ldr	r2, [r0, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r0, #12]
.LVL10749:
.LBE21740:
.LBE21746:
.LBB21747:
.LBB21726:
.LBB21727:
	str	r1, [sp, #72]
	str	r6, [sp, #76]
.LVL10750:
.L10649:
.LBE21727:
.LBE21726:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10751:
	mov	lr, r6
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21733:
.LBB21728:
	ldr	r2, .L10952+120
.LBE21728:
.LBE21733:
	str	r3, [lr]
.LBB21734:
.LBI21726:
.LBB21729:
	mov	r3, #0
.LBE21729:
.LBE21734:
	add	r4, r4, #20
.LBB21735:
.LBB21730:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21730:
.LBE21735:
	add	r5, r5, #1
.LVL10752:
	cmp	r5, #6
.LBB21736:
.LBB21731:
	strd	r2, [r4, #-8]
.LBE21731:
.LBE21736:
	add	r6, r6, #20
.LBB21737:
.LBB21732:
	str	r3, [r4, #-12]
.LBE21732:
.LBE21737:
.LVL10753:
	bne	.L10649
.LBE21747:
	ldrb	r2, [r8, #2320]	@ zero_extendqisi2
	ldrb	r3, [r8, #2396]	@ zero_extendqisi2
	cmp	r2, #1
	ldr	r1, [sp, #72]
	ldr	r6, [sp, #76]
	lsl	r3, r3, #24
.LVL10754:
	beq	.L10943
	cmp	r2, #4
	beq	.L10944
.LVL10755:
.LBB21748:
.LBI21748:
.LBB21749:
.LBE21749:
.LBE21748:
.LBB21751:
.LBB21752:
	mov	r2, #95
.LBE21752:
.LBE21751:
.LBB21755:
.LBB21756:
	str	r3, [sp, #344]
.LBE21756:
.LBE21755:
.LBB21758:
.LBB21759:
	mov	r3, #1
.LVL10756:
.LBE21759:
.LBE21758:
.LBB21762:
.LBB21753:
	add	r0, sp, #312
	strh	r2, [r0]	@ movhi
.LBE21753:
.LBE21762:
.LBB21763:
.LBB21760:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE21760:
.LBE21763:
.LBB21764:
.LBB21765:
	add	r2, sp, #340
	strh	r3, [r2]	@ movhi
.LBE21765:
.LBE21764:
.LBB21767:
.LBB21768:
	mov	r3, #239
	add	r2, sp, #332
	strh	r3, [r2]	@ movhi
.LBE21768:
.LBE21767:
.LBB21770:
.LBB21771:
	ldr	r3, [sp, #296]
.LBE21771:
.LBE21770:
.LBB21774:
.LBB21775:
	add	r0, sp, #316
.LBE21775:
.LBE21774:
.LBB21781:
.LBB21772:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #512
	str	r3, [sp, #296]
.LBE21772:
.LBE21781:
.LBB21782:
.LBB21776:
	add	r3, sp, #316
	ldrh	r2, [r3]
.LBE21776:
.LBE21782:
.LBB21783:
.LBB21784:
	add	r3, sp, #336
	ldrh	r3, [r3]
.LBE21784:
.LBE21783:
.LBB21789:
.LBB21777:
	bic	r2, r2, #4032
	bic	r2, r2, #15
.LBE21777:
.LBE21789:
.LBB21790:
.LBB21785:
	bic	r3, r3, #4048
.LBE21785:
.LBE21790:
.LBB21791:
.LBB21778:
	orr	r2, r2, #48
.LBE21778:
.LBE21791:
.LBB21792:
.LBB21786:
	bic	r3, r3, #15
.LBE21786:
.LBE21792:
.LBB21793:
.LBB21779:
	strh	r2, [r0]	@ movhi
.LBE21779:
.LBE21793:
.LBB21794:
.LBB21787:
	orr	r3, r3, #32
	add	r2, sp, #336
	strh	r3, [r2]	@ movhi
.LBE21787:
.LBE21794:
.LBB21795:
.LBB21750:
	ldr	r3, .L10952+124
	str	r3, [sp, #272]
.LVL10757:
.LBE21750:
.LBE21795:
.LBB21796:
.LBI21796:
.LBB21797:
	ldr	r3, .L10952+172
	str	r3, [sp, #280]
.LVL10758:
.LBE21797:
.LBE21796:
.LBB21798:
.LBI21798:
.LBB21799:
.LBE21799:
.LBE21798:
.LBB21801:
.LBI21770:
.LBB21773:
.LBE21773:
.LBE21801:
.LBB21802:
.LBI21802:
.LBB21803:
.LBE21803:
.LBE21802:
.LBB21805:
.LBB21800:
	ldr	r3, .L10952+128
	str	r3, [sp, #292]
.LBE21800:
.LBE21805:
.LBB21806:
.LBB21804:
	ldr	r3, .L10952+132
	str	r3, [sp, #300]
.LVL10759:
.LBE21804:
.LBE21806:
.LBB21807:
.LBI21751:
.LBB21754:
.LBE21754:
.LBE21807:
.LBB21808:
.LBI21774:
.LBB21780:
.LBE21780:
.LBE21808:
.LBB21809:
.LBI21758:
.LBB21761:
.LBE21761:
.LBE21809:
.LBB21810:
.LBI21767:
.LBB21769:
.LBE21769:
.LBE21810:
.LBB21811:
.LBI21783:
.LBB21788:
.LBE21788:
.LBE21811:
.LBB21812:
.LBI21764:
.LBB21766:
.LBE21766:
.LBE21812:
.LBB21813:
.LBI21755:
.LBB21757:
.L10651:
.LBE21757:
.LBE21813:
	ldr	r0, [r8, #2312]
	str	r1, [sp, #68]
	bl	C3D_BindProgram
.LVL10760:
.LBB21814:
.LBB21815:
.LBB21816:
.LBB21817:
.LBB21818:
.LBB21819:
	mov	lr, #1
.LBE21819:
.LBE21818:
.LBE21817:
.LBE21816:
	add	r0, r10, #22784
	ldrsb	r3, [r0, #12]
	ldr	ip, .L10952+136
	ldr	r2, .L10952+140
	ldr	r1, [sp, #68]
	add	ip, r3, ip
	add	r2, r2, r3, lsl #4
	add	r3, r0, #28
	add	r0, r0, #92
.LVL10761:
.L10653:
	vldr.32	s14, [r3]
	vldr.32	s15, [r3, #4]
	ldr	r5, [r3, #8]	@ float
	ldr	r4, [r3, #12]	@ float
.LVL10762:
.LBB21826:
.LBI21816:
.LBB21824:
.LBB21822:
.LBI21818:
.LBB21820:
.LBE21820:
.LBE21822:
.LBE21824:
.LBE21826:
.LBE21815:
	add	r3, r3, #16
.LVL10763:
	cmp	r3, r0
.LBB21828:
.LBB21827:
.LBB21825:
	vstr.32	s14, [r2, #12]
	vstr.32	s15, [r2, #8]
	str	r5, [r2, #4]	@ float
.LBB21823:
.LBB21821:
	strb	lr, [ip], #1
.LVL10764:
.LBE21821:
.LBE21823:
	str	r4, [r2], #16	@ float
.LVL10765:
.LBE21825:
.LBE21827:
.LBE21828:
	bne	.L10653
.LBE21814:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10766:
	mov	r0, #1
	ldr	r1, [r8, #2324]
	bl	C3D_TexBind
.LVL10767:
	mov	r0, #2
	ldr	r1, [r8, #2328]
	bl	C3D_TexBind
.LVL10768:
.LBB21829:
	mov	r4, #0
.LVL10769:
.L10654:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10770:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10771:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10772:
	bne	.L10654
.LBE21829:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10655
.LVL10773:
.LBB21830:
.LBI21830:
.LBB21831:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10655
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10945
.LVL10774:
.L10655:
.LBE21831:
.LBE21830:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10775:
.L10656:
.LBB21832:
	mov	r4, #0
.LVL10776:
.L10657:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10777:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10778:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10779:
	bne	.L10657
	b	.L10914
.LVL10780:
.L10643:
.LBE21832:
.LBE21887:
.LBE22128:
.LBB22129:
.LBB21713:
	mov	r5, #1
	mov	r2, r4
	mov	r4, #0
.LVL10781:
	mov	r3, #7
	mov	r1, r4
	mov	r0, r4
	strd	r4, [sp]
	bl	C3D_AlphaBlend
.LVL10782:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10783:
	mov	r2, r5
	mov	r3, r4
	mov	r1, r4
	mov	r0, r4
	str	r4, [sp, #4]
	str	r5, [sp]
	bl	C3D_AlphaBlend
.LVL10784:
	b	.L10644
.LVL10785:
.L10939:
	add	r1, r10, #29184
	add	r1, r1, #120
	bl	C3D_TexBind
.LVL10786:
	b	.L10641
.LVL10787:
.L10746:
.LBE21713:
.LBE22129:
.LBB22130:
.LBB22118:
.LBB22113:
.LBB22109:
.LBB22103:
.LBB22096:
.LBB22090:
.LBB22085:
.LBB22080:
	mov	r0, #120
	mov	fp, #0
.LVL10788:
.L10610:
	ldrb	r2, [r5, #22]	@ zero_extendqisi2
.LVL10789:
	add	r3, r5, fp
	ldrb	ip, [r3, #76]	@ zero_extendqisi2
	ldrb	lr, [r5, #20]	@ zero_extendqisi2
	ldr	r3, .L10952+152
	cmp	r2, #0
	ldr	r1, .L10952+156
	moveq	r1, r3
	cmp	lr, #0
	ldr	r2, .L10952+160
	moveq	r2, r3
	cmp	ip, #0
	ldr	lr, .L10952+164
	movne	lr, r3
	ldmib	r5, {r3, ip}
	str	lr, [sp, #84]
	ldr	lr, [r5, #84]
	str	lr, [sp, #36]
	ldrsh	lr, [r5, #14]
	str	lr, [sp, #32]
	ldrsh	lr, [r5, #12]
	str	lr, [sp, #28]
	ldrsh	lr, [r5, #18]
	str	lr, [sp, #24]
	ldrsh	lr, [r5, #16]
	str	r0, [sp, #4]
	str	lr, [sp, #20]
	ldr	lr, [sp, #84]
	str	r1, [sp, #8]
	str	r2, [sp, #12]
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L10952+168
	str	ip, [sp]
	str	lr, [sp, #16]
	add	r5, r5, fp, lsl #2
.LVL10790:
	bl	snprintf
.LVL10791:
	ldr	fp, [r5, #92]
.LVL10792:
	b	.L10605
.LVL10793:
.L10943:
.LBE22080:
.LBE22085:
.LBE22090:
.LBE22096:
.LBE22103:
.LBE22109:
.LBE22113:
.LBE22118:
.LBE22130:
.LBB22131:
.LBB21888:
.LBB21833:
.LBI21833:
.LBB21834:
.LBE21834:
.LBE21833:
.LBB21836:
.LBI21836:
.LBB21837:
.LBE21837:
.LBE21836:
.LBB21840:
.LBI21840:
.LBB21841:
.LBE21841:
.LBE21840:
.LBB21843:
.LBB21844:
	str	r3, [sp, #304]
.LBE21844:
.LBE21843:
.LBB21846:
.LBB21838:
	ldr	r3, [sp, #276]
.LVL10794:
.LBE21838:
.LBE21846:
.LBB21847:
.LBB21848:
	add	r2, sp, #296
.LBE21848:
.LBE21847:
.LBB21851:
.LBB21839:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #276]
.LBE21839:
.LBE21851:
.LBB21852:
.LBB21849:
	add	r3, sp, #296
	ldrh	r3, [r3]
	bic	r3, r3, #4048
	bic	r3, r3, #15
	orr	r3, r3, #32
	strh	r3, [r2]	@ movhi
.LBE21849:
.LBE21852:
.LBB21853:
.LBB21842:
	ldr	r3, .L10952+172
	str	r3, [sp, #280]
.LVL10795:
.LBE21842:
.LBE21853:
.LBB21854:
.LBI21854:
.LBB21855:
.LBE21855:
.LBE21854:
.LBB21857:
.LBB21858:
	str	r3, [sp, #300]
.LBE21858:
.LBE21857:
.LBB21860:
.LBB21835:
	ldr	r3, .L10952+176
	str	r3, [sp, #272]
.LBE21835:
.LBE21860:
.LBB21861:
.LBB21856:
	ldr	r3, .L10952+180
	str	r3, [sp, #292]
.LVL10796:
.LBE21856:
.LBE21861:
.LBB21862:
.LBI21847:
.LBB21850:
.LBE21850:
.LBE21862:
.LBB21863:
.LBI21857:
.LBB21859:
.LBE21859:
.LBE21863:
.LBB21864:
.LBI21843:
.LBB21845:
	b	.L10651
.LVL10797:
.L10925:
.LBE21845:
.LBE21864:
.LBE21888:
.LBE22131:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawShoujoBatch
.LVL10798:
	b	.L10635
.L10926:
.LVL10799:
.LBB22132:
.LBI22132:
.LBB22133:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r6, [fp, #3644]
.LVL10800:
	cmp	r3, #0
	beq	.L10663
.LVL10801:
	cmp	r3, #2
	bne	.L10665
.LVL10802:
.L10664:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r6, r3
	movne	r3, #6
	moveq	r3, #0
.L10666:
.LVL10803:
.LBB22134:
.LBI22134:
.LBB22135:
.LBE22135:
.LBE22134:
.LBB22137:
	mov	r5, #0
	add	r2, sp, #272
.LBE22137:
.LBB22146:
.LBB22136:
	mov	r4, r2
	str	r2, [sp, #72]
	ldr	r2, [r6, #12]
	add	r7, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r7, [sp, #68]
	str	r3, [r6, #12]
.LVL10804:
.LBE22136:
.LBE22146:
.LBB22147:
.L10667:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10805:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB22138:
.LBB22139:
	ldr	r2, .L10954+4
.LBE22139:
.LBE22138:
	str	r3, [lr]
.LBB22143:
.LBI22138:
.LBB22140:
	mov	r3, #0
.LBE22140:
.LBE22143:
	add	r4, r4, #20
.LBB22144:
.LBB22141:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE22141:
.LBE22144:
	add	r5, r5, #1
.LVL10806:
	cmp	r5, #6
.LBB22145:
.LBB22142:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE22142:
.LBE22145:
.LVL10807:
	bne	.L10667
.LBE22147:
.LVL10808:
.LBB22148:
.LBI22148:
.LBB22149:
.LBE22149:
.LBE22148:
.LBB22152:
.LBB22150:
	ldr	r3, .L10954+8
.LBE22150:
.LBE22152:
	ldr	r0, [r8, #2312]
.LBB22153:
.LBB22151:
	str	r3, [sp, #272]
.LVL10809:
.LBE22151:
.LBE22153:
.LBB22154:
.LBI22154:
.LBB22155:
	ldr	r3, .L10954+12
	str	r3, [sp, #280]
.LVL10810:
.LBE22155:
.LBE22154:
	bl	C3D_BindProgram
.LVL10811:
.LBB22156:
	mov	ip, #0
.LBB22157:
.LBB22158:
.LBB22159:
.LBB22160:
.LBB22161:
	mov	lr, #1
.LBE22161:
.LBE22160:
.LBE22159:
.LBE22158:
	add	r3, r10, #22784
	ldrsb	r3, [r3, #12]
	ldr	r0, .L10954+16
	ldr	r2, .L10954+20
	add	r0, r3, r0
	add	r2, r2, r3, lsl #4
.LVL10812:
.L10668:
	and	r3, ip, #1
	add	r3, r10, r3, lsl #4
	add	r3, r3, #22528
	ldr	r5, [r3, #116]	@ float
	ldr	r4, [r3, #120]	@ float
	ldr	r1, [r3, #124]	@ float
.LBE22157:
	add	ip, ip, #1
.LVL10813:
.LBB22168:
	ldr	r3, [r3, #128]	@ float
.LBE22168:
	cmp	ip, #4
.LBB22169:
.LVL10814:
.LBB22167:
.LBI22158:
.LBB22166:
.LBB22164:
.LBI22160:
.LBB22162:
.LBE22162:
.LBE22164:
	str	r5, [r2, #12]	@ float
	str	r4, [r2, #8]	@ float
	str	r1, [r2, #4]	@ float
.LBB22165:
.LBB22163:
	strb	lr, [r0], #1
.LVL10815:
.LBE22163:
.LBE22165:
	str	r3, [r2], #16	@ float
.LVL10816:
.LBE22166:
.LBE22167:
.LBE22169:
	bne	.L10668
.LBE22156:
.LBB22170:
	mov	r4, #0
.LBE22170:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10817:
	mov	r1, r6
	mov	r0, #1
	bl	C3D_TexBind
.LVL10818:
.LBB22171:
	ldr	r5, [sp, #72]
.LVL10819:
.L10669:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10820:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10821:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10822:
	bne	.L10669
.LBE22171:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10670
.LVL10823:
.LBB22172:
.LBI22172:
.LBB22173:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10670
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10946
.LVL10824:
.L10670:
.LBE22173:
.LBE22172:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10825:
.L10671:
.LBB22174:
	mov	r4, #0
.LVL10826:
.L10672:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10827:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10828:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10829:
	bne	.L10672
	b	.L10915
.LVL10830:
.L10663:
.LBE22174:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10664
.LVL10831:
.L10665:
.LBE22133:
.LBE22132:
.LBB22178:
.LBB21889:
.LBB21865:
	mov	r3, #0
	b	.L10666
.LVL10832:
.L10928:
.LBE21865:
.LBE21889:
.LBE22178:
.LBB22179:
.LBI22179:
.LBB22180:
.LBB22181:
	mov	r7, r4
	add	r2, sp, #272
.LBE22181:
	mov	r4, r2
.LBB22190:
.LBB22182:
.LBB22183:
	mov	r5, r7
	add	r3, sp, #152
.LBE22183:
.LBE22182:
.LBE22190:
	ldr	r6, [fp, #3644]
.LVL10833:
.LBB22191:
	str	r3, [sp, #76]
	str	r2, [sp, #72]
.LBE22191:
	str	r3, [sp, #68]
.LVL10834:
.L10684:
.LBB22192:
	mov	r0, r7
	bl	C3D_GetTexEnv
.LVL10835:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r4, r4, #20
	str	r3, [lr]
.LBB22187:
.LBI22182:
.LBB22184:
	ldr	r3, .L10954+4
.LBE22184:
.LBE22187:
	add	r7, r7, #1
.LVL10836:
.LBB22188:
.LBB22185:
	str	r3, [r4, #-20]
	mvn	r3, #0
.LBE22185:
.LBE22188:
	cmp	r7, #6
.LBB22189:
.LBB22186:
	stmdb	r4, {r3, r5}
	str	r5, [r4, #-16]
	str	r5, [r4, #-12]
.LBE22186:
.LBE22189:
.LVL10837:
	bne	.L10684
.LBE22192:
	ldrb	r7, [r8, #2401]	@ zero_extendqisi2
.LVL10838:
	cmp	r7, #1
	beq	.L10947
	cmp	r7, #2
	str	r5, [sp]
	beq	.L10948
.LVL10839:
.LBB22193:
.LBI22193:
.LBB22194:
.LBE22194:
.LBE22193:
.LBB22197:
.LBI22197:
.LBB22198:
	mov	r4, #1
.LBE22198:
.LBE22197:
	mov	r1, #0
.LBB22201:
.LBB22195:
	ldr	r3, .L10954+24
.LBE22195:
.LBE22201:
.LBB22202:
.LBB22199:
	add	r0, sp, #280
.LBE22199:
.LBE22202:
	mov	r2, #4
.LBB22203:
.LBB22196:
	str	r3, [sp, #272]
.LBE22196:
.LBE22203:
	str	r4, [sp, #4]
	mov	r3, #2
.LBB22204:
.LBB22200:
	strh	r4, [r0]	@ movhi
.LVL10840:
.LBE22200:
.LBE22204:
	mov	r0, r1
	bl	C3D_AlphaBlend
.LVL10841:
	ldr	r6, [sp, #100]
.LVL10842:
	add	r5, r10, #22784
	ldr	r0, [r6, #536]
	bl	C3D_BindProgram
.LVL10843:
.LBB22205:
.LBB22206:
	mov	r1, #1065353216
	mov	r2, #0
.LBE22206:
.LBE22205:
	add	ip, r6, #540
	ldrsb	ip, [ip]
.LVL10844:
.LBB22216:
.LBI22205:
.LBB22213:
.LBB22207:
.LBI22207:
.LBB22208:
.LBE22208:
.LBE22207:
	ldr	r3, .L10954+20
.LBB22211:
.LBB22209:
	ldr	lr, .L10954+16
.LBE22209:
.LBE22211:
	add	r3, r3, ip, lsl #4
.LBE22213:
.LBE22216:
	mov	r0, #0
.LBB22217:
.LBB22214:
	str	r1, [r3, #12]	@ float
	str	r1, [r3, #8]	@ float
.LBE22214:
.LBE22217:
	add	r1, r5, #112
.LBB22218:
.LBB22215:
.LBB22212:
.LBB22210:
	strb	r4, [lr, ip]
.LVL10845:
.LBE22210:
.LBE22212:
	str	r2, [r3, #4]	@ float
	str	r2, [r3]	@ float
.LVL10846:
.LBE22215:
.LBE22218:
	bl	C3D_TexBind
.LVL10847:
	mov	r0, r4
	add	r1, r5, #136
	bl	C3D_TexBind
.LVL10848:
.L10688:
.LBB22219:
	mov	r4, #0
	ldr	r5, [sp, #72]
.LVL10849:
.L10690:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10850:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10851:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10852:
	bne	.L10690
.LBE22219:
.LBB22220:
	mov	r4, #0
.LVL10853:
.LBE22220:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10854:
.LBB22221:
	ldr	r5, [sp, #76]
.LVL10855:
.L10691:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10856:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10857:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10858:
	bne	.L10691
.LBE22221:
	cmp	r7, #2
	beq	.L10692
.LVL10859:
.LBB22222:
	mov	r1, #0
	ldr	r3, .L10954+28
.LBE22222:
	ldr	r0, [fp, #3768]
.LBB22223:
	str	r1, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10860:
	str	r1, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10861:
.LBE22223:
	bl	C3D_BindProgram
.LVL10862:
.L10692:
	ldrb	r3, [r8, #2401]	@ zero_extendqisi2
	cmp	r3, #1
	beq	.L10693
	mov	r0, r10
	bl	applyBlend
.LVL10863:
.L10693:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L10635
.L10927:
.LBE22180:
.LBE22179:
.LVL10864:
.LBB22306:
.LBI22306:
.LBB22307:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10865:
	cmp	r3, #0
	beq	.L10674
.LVL10866:
	cmp	r3, #2
	bne	.L10676
.LVL10867:
.L10675:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r1, r3
	movne	r3, #6
	moveq	r3, #0
.L10677:
.LVL10868:
.LBB22308:
.LBI22308:
.LBB22309:
	add	r7, sp, #272
.LBE22309:
.LBE22308:
.LBB22311:
	mov	r5, #0
.LBE22311:
.LBB22320:
.LBB22310:
	mov	r4, r7
	ldr	r2, [r1, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r1, #12]
.LVL10869:
.LBE22310:
.LBE22320:
.LBB22321:
.L10678:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10870:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB22312:
.LBB22313:
	ldr	r2, .L10954+4
.LBE22313:
.LBE22312:
	str	r3, [lr]
.LBB22317:
.LBI22312:
.LBB22314:
	mov	r3, #0
.LBE22314:
.LBE22317:
	add	r4, r4, #20
.LBB22318:
.LBB22315:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE22315:
.LBE22318:
	add	r5, r5, #1
.LVL10871:
	cmp	r5, #6
.LBB22319:
.LBB22316:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE22316:
.LBE22319:
.LVL10872:
	bne	.L10678
.LBE22321:
.LVL10873:
.LBB22322:
.LBI22322:
.LBB22323:
.LBE22323:
.LBE22322:
.LBB22325:
.LBI22325:
.LBB22326:
.LBE22326:
.LBE22325:
.LBB22328:
.LBI22328:
.LBB22329:
.LBE22329:
.LBE22328:
.LBB22332:
.LBB22333:
	mov	r1, #62
.LBE22333:
.LBE22332:
.LBB22336:
.LBB22330:
	mov	r3, #2
.LBE22330:
.LBE22336:
.LBB22337:
.LBB22338:
	mov	r2, #253
.LBE22338:
.LBE22337:
.LBB22341:
.LBB22334:
	add	r0, sp, #292
	strh	r1, [r0]	@ movhi
.LBE22334:
.LBE22341:
.LBB22342:
.LBB22331:
	add	r1, sp, #288
	strh	r3, [r1]	@ movhi
.LVL10874:
.LBE22331:
.LBE22342:
.LBB22343:
.LBB22344:
	add	r1, sp, #308
	strh	r3, [r1]	@ movhi
.LBE22344:
.LBE22343:
.LBB22346:
.LBB22339:
	add	r1, sp, #312
	strh	r2, [r1]	@ movhi
.LBE22339:
.LBE22346:
.LBB22347:
.LBB22348:
	add	r1, sp, #372
	strh	r2, [r1, #2]	@ movhi
.LBE22348:
.LBE22347:
.LBB22351:
.LBB22352:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE22352:
.LBE22351:
.LBB22354:
.LBB22355:
	add	r2, sp, #328
	strh	r3, [r2]	@ movhi
.LBE22355:
.LBE22354:
.LBB22357:
.LBB22358:
	mov	r3, #5
	add	r2, sp, #300
	strh	r3, [r2]	@ movhi
.LBE22358:
.LBE22357:
.LBB22360:
.LBB22361:
	ldr	r3, [sp, #336]
.LBE22361:
.LBE22360:
.LBB22364:
	mov	r4, #0
.LBE22364:
.LBB22365:
.LBB22362:
	bic	r3, r3, #16449536
	bic	r3, r3, #53248
	orr	r3, r3, #270336
	str	r3, [sp, #336]
.LBE22362:
.LBE22365:
.LBB22366:
.LBB22367:
	ldr	r3, [sp, #376]
.LBE22367:
.LBE22366:
.LBB22370:
.LBB22349:
	add	r1, r1, #2
.LBE22349:
.LBE22370:
.LBB22371:
.LBB22368:
	bic	r3, r3, #16646144
	bic	r3, r3, #61440
	orr	r3, r3, #65536
	str	r3, [sp, #376]
.LBE22368:
.LBE22371:
.LBB22372:
.LBB22373:
	ldr	r3, [sp, #356]
	and	r3, r3, #-16777216
	orr	r3, r3, #25088
	str	r3, [sp, #356]
.LBE22373:
.LBE22372:
.LBB22375:
.LBB22376:
	ldr	r3, .L10954+32
	str	r3, [sp, #340]
.LBE22376:
.LBE22375:
.LBB22378:
.LBB22379:
	str	r3, [sp, #348]
.LBE22379:
.LBE22378:
.LBB22381:
.LBB22324:
	ldr	r3, .L10954+36
	str	r3, [sp, #272]
.LVL10875:
.LBE22324:
.LBE22381:
.LBB22382:
.LBB22327:
	ldr	r3, .L10954+40
	str	r3, [sp, #280]
.LVL10876:
.LBE22327:
.LBE22382:
.LBB22383:
.LBI22383:
.LBB22384:
	ldr	r3, [r8, #2284]
	str	r3, [sp, #284]
.LVL10877:
.LBE22384:
.LBE22383:
.LBB22385:
.LBI22332:
.LBB22335:
.LBE22335:
.LBE22385:
.LBB22386:
.LBI22357:
.LBB22359:
.LBE22359:
.LBE22386:
.LBB22387:
.LBI22343:
.LBB22345:
.LBE22345:
.LBE22387:
.LBB22388:
.LBI22388:
.LBB22389:
	ldr	r3, [r8, #2288]
	str	r3, [sp, #304]
.LVL10878:
.LBE22389:
.LBE22388:
.LBB22390:
.LBI22337:
.LBB22340:
.LBE22340:
.LBE22390:
.LBB22391:
.LBI22351:
.LBB22353:
.LBE22353:
.LBE22391:
.LBB22392:
.LBI22354:
.LBB22356:
.LBE22356:
.LBE22392:
.LBB22393:
.LBI22393:
.LBB22394:
.LBE22394:
.LBE22393:
.LBB22396:
.LBI22375:
.LBB22377:
.LBE22377:
.LBE22396:
.LBB22397:
.LBI22378:
.LBB22380:
.LBE22380:
.LBE22397:
.LBB22398:
.LBI22360:
.LBB22363:
.LBE22363:
.LBE22398:
.LBB22399:
.LBI22399:
.LBB22400:
.LBE22400:
.LBE22399:
.LBB22402:
.LBI22372:
.LBB22374:
.LBE22374:
.LBE22402:
.LBB22403:
.LBI22403:
.LBB22404:
.LBE22404:
.LBE22403:
.LBB22406:
.LBB22395:
	ldr	r3, .L10954+44
	str	r3, [sp, #332]
.LBE22395:
.LBE22406:
.LBB22407:
.LBB22401:
	add	r3, r3, #3552
	add	r3, r3, #4
	str	r3, [sp, #352]
.LBE22401:
.LBE22407:
.LBB22408:
.LBB22405:
	ldr	r3, .L10954+48
	str	r3, [sp, #360]
.LVL10879:
.LBE22405:
.LBE22408:
.LBB22409:
.LBI22409:
.LBB22410:
.LBE22410:
.LBE22409:
.LBB22412:
.LBI22412:
.LBB22413:
	ldr	r3, [r8, #2292]
	str	r3, [sp, #364]
.LVL10880:
.LBE22413:
.LBE22412:
.LBB22414:
.LBI22414:
.LBB22415:
.LBE22415:
.LBE22414:
.LBB22417:
.LBI22347:
.LBB22350:
.LBE22350:
.LBE22417:
.LBB22418:
.LBI22366:
.LBB22369:
.LBE22369:
.LBE22418:
.LBB22419:
.LBB22411:
	ldr	r3, .L10954+52
	str	r3, [sp, #370]	@ unaligned
.LBE22411:
.LBE22419:
.LBB22420:
.LBB22416:
	ldr	r3, .L10954+12
	str	r3, [sp, #380]
.LVL10881:
.LBE22416:
.LBE22420:
.LBB22421:
.L10679:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10882:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10883:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10884:
	bne	.L10679
.LBE22421:
	mov	r1, #1
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10885:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10680
.LVL10886:
.LBB22422:
.LBI22422:
.LBB22423:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10680
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10949
.LVL10887:
.L10680:
.LBE22423:
.LBE22422:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10888:
.L10681:
	mov	r0, #3
	ldrb	r1, [r8, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10889:
.LBB22424:
	mov	r4, #0
.LVL10890:
.L10682:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10891:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10892:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10893:
	bne	.L10682
	b	.L10693
.LVL10894:
.L10944:
.LBE22424:
.LBE22307:
.LBE22306:
.LBB22427:
.LBB21890:
.LBB21866:
.LBI21866:
.LBB21867:
.LBE21867:
.LBE21866:
.LBB21869:
.LBB21870:
	ldr	r3, [sp, #296]
.LVL10895:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #296]
.LVL10896:
.LBE21870:
.LBE21869:
.LBB21872:
.LBB21873:
	ldr	r3, .L10954+12
	str	r3, [sp, #280]
.LBE21873:
.LBE21872:
.LBB21875:
.LBB21876:
	str	r3, [sp, #300]
.LBE21876:
.LBE21875:
.LBB21878:
.LBB21868:
	ldr	r3, .L10954+56
	str	r3, [sp, #272]
.LVL10897:
.LBE21868:
.LBE21878:
.LBB21879:
.LBI21872:
.LBB21874:
.LBE21874:
.LBE21879:
.LBB21880:
.LBI21880:
.LBB21881:
.LBE21881:
.LBE21880:
.LBB21883:
.LBI21869:
.LBB21871:
.LBE21871:
.LBE21883:
.LBB21884:
.LBI21875:
.LBB21877:
.LBE21877:
.LBE21884:
.LBB21885:
.LBB21882:
	ldr	r3, .L10954+60
	str	r3, [sp, #292]
	b	.L10651
.LVL10898:
.L10945:
.LBE21882:
.LBE21885:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10899:
	b	.L10656
.LVL10900:
.L10941:
.LBE21890:
.LBE22427:
	bl	drawHologramBatch
.LVL10901:
	b	.L10635
.LVL10902:
.L10940:
	bl	drawTexScrollBatch
.LVL10903:
	b	.L10635
.LVL10904:
.L10934:
.LBB22428:
.LBB22119:
.LBB22114:
.LBB22110:
.LBB22104:
.LBB22097:
.LBB22091:
.LBB22086:
.LBB22081:
	mov	r0, #121
	mov	fp, #1
	b	.L10610
.LVL10905:
.L10903:
.LBE22081:
.LBE22086:
.LBE22091:
.LBE22097:
.LBE22104:
.LBE22110:
.LBE22114:
.LBE22119:
.LBE22428:
.LBB22429:
.LBB21990:
.LBB21989:
.LBB21950:
.LBB21948:
	cmp	r3, #255
.LBB21945:
.LBB21940:
.LBB21935:
.LBB21932:
	movne	r5, #255
.LBE21932:
.LBE21935:
.LBE21940:
.LBE21945:
	bne	.L10733
.LVL10906:
.L10709:
.LBB21946:
.LBB21941:
.LBB21936:
.LBB21933:
	mov	r3, #-16777216
	b	.L10734
.LVL10907:
.L10902:
.LBE21933:
.LBE21936:
.LBE21941:
.LBE21946:
	cmp	r3, #0
	bne	.L10733
.LVL10908:
.L10707:
.LBB21947:
.LBB21942:
.LBB21937:
.LBB21934:
	mov	r3, #0
	b	.L10734
.LVL10909:
.L10930:
.LBE21934:
.LBE21937:
.LBE21942:
.LBE21947:
.LBE21948:
.LBE21950:
.LBE21989:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10910:
	b	.L10713
.LVL10911:
.L10674:
.LBE21990:
.LBE22429:
.LBB22430:
.LBB22425:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10675
.LVL10912:
.L10676:
.LBE22425:
.LBE22430:
.LBB22431:
.LBB22176:
.LBB22175:
	mov	r3, #0
	b	.L10677
.LVL10913:
.L10590:
.LBE22175:
.LBE22176:
.LBE22431:
.LBB22432:
.LBB22120:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	movne	r1, #1
	strne	r1, [sp, #76]
	bne	.L10592
	b	.L10588
.LVL10914:
.L10740:
.LBB22115:
	mov	r1, #1
	b	.L10591
.LVL10915:
.L10695:
.LBE22115:
.LBE22120:
.LBE22432:
.LBB22433:
	cmp	r3, #0
	beq	.L10715
.LVL10916:
	cmp	r3, #2
	bne	.L10717
.LVL10917:
.L10716:
	add	r3, r10, #15808
	add	r3, r3, #56
	subs	r3, r7, r3
	movne	r3, #1
.L10718:
.LVL10918:
.LBB22434:
.LBI22434:
.LBB22435:
	ldr	r2, [r7, #12]
.LBE22435:
.LBE22434:
	ldrb	r5, [fp, #3772]	@ zero_extendqisi2
.LBB22438:
.LBB22436:
	rsb	r3, r3, #0
.LVL10919:
	and	r3, r3, #6
.LVL10920:
	bic	r2, r2, #6
	orr	r3, r2, r3
.LBE22436:
.LBE22438:
	cmp	r5, #0
.LBB22439:
.LBB22437:
	str	r3, [r7, #12]
.LVL10921:
.LBE22437:
.LBE22439:
	beq	.L10719
	ldr	r2, [fp, #3768]
	ldr	r3, [fp, #424]
	cmp	r2, r3
	beq	.L10720
.LVL10922:
.LBB22440:
	ldr	r3, .L10954+64
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10950
.L10721:
.LBE22440:
	ldr	r0, [fp, #424]
	bl	C3D_BindProgram
.LVL10923:
.L10719:
	mov	r4, r5
.L10720:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	sub	r3, r3, #12
	cmp	r3, #1
	bls	.L10722
.L10724:
	mov	r6, #1
.L10723:
.LVL10924:
.LBB22441:
	mov	r5, #0
.LBB22442:
	add	r7, r10, #20992
	add	r7, r7, #124
.LVL10925:
.L10730:
.LBE22442:
	cmp	r6, #1
	beq	.L10725
.LBB22443:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10926:
	ldrb	r2, [r7, r5]	@ zero_extendqisi2
	mov	r1, #1
	cmp	r2, #0
	movne	r2, #1
	lslne	r2, r2, r5
	cmp	r5, #0
	ldrbeq	r3, [r8, #639]	@ zero_extendqisi2
	mov	r0, #0
	orreq	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10927:
.L10725:
.LBE22443:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3644]
	cmp	r3, #0
	beq	.L10728
.LVL10928:
.LBB22444:
.LBI22444:
.LBB22445:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10728
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10951
.LVL10929:
.L10728:
.LBE22445:
.LBE22444:
	mov	r0, r10
	ldr	r3, [sp, #64]
	ldr	r2, [fp, #3608]
	bl	drawWithTexture
.LVL10930:
.L10729:
	add	r5, r5, #1
.LVL10931:
	cmp	r6, r5
	bne	.L10730
.LBE22441:
	cmp	r6, #1
	beq	.L10731
	mov	r5, #0
.LVL10932:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10933:
.LBB22446:
.LBI22446:
.LBB22447:
	mov	r1, #1
	ldrb	r2, [r8, #638]	@ zero_extendqisi2
	ldrb	r3, [r8, #637]	@ zero_extendqisi2
	lsl	r2, r2, #2
	orr	r2, r2, r3, lsl r1
	ldrb	r3, [r8, #636]	@ zero_extendqisi2
	mov	r0, r5
	orr	r2, r2, r3
	ldrb	r3, [r8, #639]	@ zero_extendqisi2
	orr	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10934:
.L10731:
.LBE22447:
.LBE22446:
	cmp	r4, #0
	beq	.L10635
	ldr	r0, [fp, #3768]
	bl	C3D_BindProgram
.LVL10935:
	b	.L10635
.LVL10936:
.L10951:
.LBB22448:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10937:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawBothEyes
.LVL10938:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L10729
.LVL10939:
.L10722:
.LBE22448:
	ldrb	r3, [r8, #1624]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10724
	ldrb	r3, [r8, #1625]	@ zero_extendqisi2
	cmp	r3, #0
	moveq	r6, #3
	movne	r6, #1
	b	.L10723
.LVL10940:
.L10715:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10716
.LVL10941:
.L10717:
	mov	r3, #0
	b	.L10718
.LVL10942:
.L10950:
.LBB22449:
	mov	r2, #1
	ldr	r0, .L10954+68
	strb	r2, [r3]
	bl	logWarn
.LVL10943:
	b	.L10721
.LVL10944:
.L10929:
.LBE22449:
.LBE22433:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawMultiBatch
.LVL10945:
	b	.L10635
.LVL10946:
.L10948:
.LBB22450:
.LBB22305:
.LBB22224:
.LBI22224:
.LBB22225:
.LBE22225:
.LBE22224:
	mov	r3, #1
	mov	r1, #0
	mov	r2, r3
	mov	r0, r1
	str	r3, [sp, #4]
.LBB22227:
.LBB22226:
	str	r5, [sp, #272]
.LVL10947:
.LBE22226:
.LBE22227:
	bl	C3D_AlphaBlend
.LVL10948:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10949:
	b	.L10688
.L10947:
.LBB22228:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBB22229:
.LBB22230:
	mov	r2, #8
.LBE22230:
.LBE22229:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
.LBB22233:
.LBB22234:
	mov	r4, #1
.LBE22234:
.LBE22233:
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB22237:
.LBB22238:
	ldr	r1, [r6, #12]
.LBE22238:
.LBE22237:
	lsrne	r3, r3, #5
.LVL10950:
.LBB22240:
.LBI22237:
.LBB22239:
	rsb	r3, r3, #0
.LVL10951:
	bic	r1, r1, #6
	and	r3, r3, #6
.LVL10952:
	orr	r3, r1, r3
	str	r3, [r6, #12]
.LVL10953:
.LBE22239:
.LBE22240:
.LBB22241:
.LBI22241:
.LBB22242:
.LBE22242:
.LBE22241:
.LBB22244:
.LBI22233:
.LBB22235:
.LBE22235:
.LBE22244:
	ldrb	r3, [r8, #2412]	@ zero_extendqisi2
	lsl	r3, r3, r2
	orr	r3, r3, #-16777216
.LBB22245:
.LBB22246:
	str	r3, [sp, #324]
.LBE22246:
.LBE22245:
.LBB22248:
.LBB22243:
	ldr	r3, .L10954+72
	str	r3, [sp, #272]
.LBE22243:
.LBE22248:
.LBB22249:
.LBB22236:
	add	r3, sp, #280
	strh	r4, [r3]	@ movhi
.LVL10954:
.LBE22236:
.LBE22249:
.LBB22250:
.LBI22250:
.LBB22251:
.LBE22251:
.LBE22250:
.LBB22254:
.LBB22231:
	add	r3, sp, #300
	strh	r2, [r3]	@ movhi
.LBE22231:
.LBE22254:
.LBB22255:
.LBB22256:
	add	r3, sp, #320
	strh	r2, [r3]	@ movhi
.LBE22256:
.LBE22255:
.LBB22258:
.LBB22252:
	ldr	r3, .L10954+76
.LBE22252:
.LBE22258:
.LBB22259:
.LBB22260:
	add	r2, sp, #292
.LBE22260:
.LBE22259:
.LBB22262:
.LBB22253:
	str	r3, [sp, #284]
.LVL10955:
.LBE22253:
.LBE22262:
.LBB22263:
.LBI22259:
.LBB22261:
	ldr	r3, .L10954+80
	strh	r3, [r2]	@ movhi
.LVL10956:
.LBE22261:
.LBE22263:
.LBB22264:
.LBI22229:
.LBB22232:
.LBE22232:
.LBE22264:
.LBB22265:
.LBI22265:
.LBB22266:
	ldr	r3, .L10954+84
.LBE22266:
.LBE22265:
.LBB22268:
.LBB22269:
	add	r2, sp, #312
.LVL10957:
.LBE22269:
.LBE22268:
.LBB22271:
.LBB22267:
	str	r3, [sp, #304]
.LVL10958:
.LBE22267:
.LBE22271:
.LBB22272:
.LBI22268:
.LBB22270:
	ldr	r3, .L10954+88
	strh	r3, [r2]	@ movhi
.LVL10959:
.LBE22270:
.LBE22272:
.LBB22273:
.LBI22255:
.LBB22257:
.LBE22257:
.LBE22273:
.LBB22274:
.LBI22245:
.LBB22247:
.LBE22247:
.LBE22274:
.LBB22275:
.LBI22275:
.LBB22276:
	ldr	r3, .L10954+4
	str	r3, [sp, #332]
.LVL10960:
.LBE22276:
.LBE22275:
.LBB22277:
.LBI22277:
.LBB22278:
	ldr	r3, .L10954+12
	str	r3, [sp, #340]
.LVL10961:
.LBE22278:
.LBE22277:
	ldr	r3, [sp, #100]
	ldr	r0, [r3, #536]
	bl	C3D_BindProgram
.LVL10962:
	add	r3, r8, #2400
.LBB22279:
.LBB22280:
	mov	lr, #1065353216
.LBE22280:
.LBE22279:
	vldr.32	s15, [r3, #8]
.LBB22291:
.LBB22285:
	vldr.32	s13, .L10954
.LBE22285:
.LBE22291:
	vldr.32	s14, [r3, #4]
.LVL10963:
	ldr	r3, [sp, #100]
.LBB22292:
.LBB22286:
	ldr	r2, .L10954+20
.LBE22286:
.LBE22292:
	add	ip, r3, #540
	ldrsb	r3, [ip]
.LVL10964:
.LBB22293:
.LBI22279:
.LBB22287:
.LBB22281:
.LBI22281:
.LBB22282:
	ldr	r1, .L10954+16
.LBE22282:
.LBE22281:
.LBE22287:
.LBE22293:
	ldrsb	ip, [ip, #1]
.LBB22294:
.LBB22288:
.LBB22284:
.LBB22283:
	strb	r4, [r1, r3]
.LVL10965:
.LBE22283:
.LBE22284:
.LBE22288:
.LBE22294:
	mov	r0, #0
.LBB22295:
.LBB22289:
	add	r3, r2, r3, lsl #4
.LVL10966:
.LBE22289:
.LBE22295:
.LBB22296:
.LBB22297:
.LBB22298:
.LBB22299:
	strb	r4, [r1, ip]
.LBE22299:
.LBE22298:
	add	ip, r2, ip, lsl #4
.LBE22297:
.LBE22296:
	mov	r1, r6
.LBB22303:
.LBB22290:
	vstr.32	s14, [r3, #4]
	vstr.32	s13, [r3]
	str	lr, [r3, #12]	@ float
	str	lr, [r3, #8]	@ float
.LVL10967:
.LBE22290:
.LBE22303:
.LBB22304:
.LBI22296:
.LBB22302:
.LBB22301:
.LBI22298:
.LBB22300:
.LBE22300:
.LBE22301:
	vstr.32	s15, [ip, #4]
	vstr.32	s13, [ip]
	str	lr, [ip, #12]	@ float
	str	lr, [ip, #8]	@ float
.LVL10968:
.LBE22302:
.LBE22304:
	bl	C3D_TexBind
.LVL10969:
	mov	r1, r6
	mov	r0, r4
	bl	C3D_TexBind
.LVL10970:
	mov	r1, r6
	mov	r0, #2
	bl	C3D_TexBind
.LVL10971:
	b	.L10688
.LVL10972:
.L10946:
.LBE22228:
.LBE22305:
.LBE22450:
.LBB22451:
.LBB22177:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10973:
	b	.L10671
.LVL10974:
.L10949:
.LBE22177:
.LBE22451:
.LBB22452:
.LBB22426:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10975:
	b	.L10681
.LVL10976:
.L10739:
.LBE22426:
.LBE22452:
.LBB22453:
.LBB22121:
	mov	r1, #0
	b	.L10591
.LVL10977:
.L10619:
.LBB22116:
.LBB22111:
.LBB22105:
.LBB22098:
	ldr	r3, .L10954+92
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
	b	.L10617
.L10955:
	.align	2
.L10954:
	.word	0
	.word	983055
	.word	196612
	.word	65537
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	917571
	.word	__C3D_Context
	.word	131074
	.word	196835
	.word	65541
	.word	16711935
	.word	131076
	.word	983042
	.word	196611
	.word	6226015
	.word	logged_.6
	.word	.LC308
	.word	196836
	.word	-16776961
	.word	4069
	.word	-65536
	.word	4067
	.word	.LC303
.LBE22098:
.LBE22105:
.LBE22111:
.LBE22116:
.LBE22121:
.LBE22453:
.LFE442:
	.size	flushBatch, .-flushBatch
presentBottom:
.LVL19138:
.LFB1053:
	@ args = 0, pretend = 0, frame = 72
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10}
	add	r5, r0, #12288
	ldr	r10, [r5, #440]
	sub	sp, sp, #84
	cmp	r10, #0
	beq	.L18672
	ldrb	r4, [r5, #3560]	@ zero_extendqisi2
	cmp	r4, #0
	beq	.L18792
.LVL19139:
.L18672:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL19140:
.L18792:
	str	r2, [sp, #8]
.LBB32024:
.LBB32025:
	ldrb	r2, [r5, #3204]	@ zero_extendqisi2
.LVL19141:
	mov	r9, r1
	cmp	r2, #0
	mov	r6, r0
.LBE32025:
.LBE32024:
.LVL19142:
.LBB32074:
.LBI32024:
.LBB32068:
	beq	.L18674
.LVL19143:
	ldr	r0, [r5, #3324]
.LVL19144:
	cmp	r0, #0
	strbeq	r0, [r5, #3204]
	beq	.L18674
	ldr	fp, [r0, #-16]
.LVL19145:
.LBE32068:
.LBE32074:
	vldr.32	s7, [r1, #4]	@ int
.LBB32075:
.LBB32069:
.LBB32026:
	cmp	fp, #0
.LBE32026:
.LBE32069:
.LBE32075:
	vldr.32	s6, [r1, #8]	@ int
.LBB32076:
.LBB32070:
	strb	r4, [r5, #3204]
.LBB32028:
.LVL19146:
	ble	.L18674
.LBE32028:
	vldr.32	s11, .L18800
	vldr.32	s18, .L18800+4
	vmov.f32	s8, s11
	vmov.f32	s10, s18
	add	r0, r0, #20
	add	r8, sp, #64
	add	r7, sp, #48
.LVL19147:
.L18676:
.LBB32029:
.LBB32027:
	add	r1, r0, #16
	stm	sp, {r7, r8}
	add	r3, sp, #44
	add	r2, sp, #40
	bl	recOpBounds
.LVL19148:
	vldr.32	s12, [sp, #40]
.LVL19149:
	vldr.32	s13, [sp, #44]
	vcmpe.f32	s12, s10
	vldr.32	s14, [sp, #48]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s18
	vldr.32	s15, [sp, #64]
	vmovle.f32	s10, s12
.LVL19150:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s8, s14
	vmovle.f32	s18, s13
.LVL19151:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s15
	vmovle.f32	s8, s14
.LVL19152:
	vmrs	APSR_nzcv, FPSCR
.LBE32027:
	add	r4, r4, #1
.LVL19153:
	vmovle.f32	s11, s15
.LVL19154:
	cmp	fp, r4
	add	r0, r0, #72
	bne	.L18676
.LBE32029:
.LVL19155:
	vldr.32	s13, .L18800+8
	vcmpe.f32	s10, #0
	vcvt.f32.s32	s15, s7
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s18, s13
	vcvt.f32.s32	s14, s6
	vmovle.f32	s10, s13
.LVL19156:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s8
	vmovle.f32	s18, s13
.LVL19157:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s11
	vmovle.f32	s8, s15
.LVL19158:
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s11, s14
.LVL19159:
	vcmpe.f32	s18, s11
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s10, s8
	movge	r2, #1
	movlt	r2, #0
	vmrs	APSR_nzcv, FPSCR
	orrge	r2, r2, #1
	cmp	r2, #0
	bne	.L18674
.LVL19160:
	vsub.f32	s14, s8, s10
	vldr.32	s13, .L18800+12
	vcmpe.f32	s14, s13
	vmrs	APSR_nzcv, FPSCR
	ble	.L18785
	vldr.32	s13, .L18800+44
	vdiv.f32	s16, s13, s14
.LVL19161:
.L18684:
	vsub.f32	s11, s11, s18
.LVL19162:
	vldr.32	s14, .L18800+48
	vmul.f32	s13, s11, s16
	vcmpe.f32	s13, s14
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s19, s13
	vdivgt.f32	s16, s14, s11
.LVL19163:
	vmulgt.f32	s19, s11, s16
.L18686:
	vldr.32	s13, .L18800+44
	vmov.f32	s0, s13
	vldr.32	s14, .L18800+40
	vmls.f32	s0, s15, s16
	vmul.f32	s0, s0, s14
	vstr.32	s8, [sp, #12]	@ int
	vstr.32	s10, [sp, #8]	@ int
.LVL19164:
	vstr.32	s13, [sp, #16]	@ int
	bl	floorf
.LVL19165:
	vldr.32	s10, [sp, #8]	@ int
	vmul.f32	s14, s10, s16
	vadd.f32	s15, s0, s14
	vcmpe.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s17, s0
.LVL19166:
	vldr.32	s8, [sp, #12]	@ int
	bmi	.L18688
	vmov.f32	s15, s0
	vldr.32	s13, [sp, #16]	@ int
	vmla.f32	s15, s8, s16
	vcmpe.f32	s15, s13
	vmrs	APSR_nzcv, FPSCR
	bgt	.L18688
.LVL19167:
.L18689:
	vmul.f32	s0, s18, s16
	bl	floorf
.LVL19168:
	ldrb	r9, [r5, #3480]	@ zero_extendqisi2
.LVL19169:
	vmov.f32	s18, s0
.LVL19170:
	cmp	r9, #0
	vldr.32	s15, .L18800+48
	bne	.L18793
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L18800+40
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL19171:
.LBB32030:
.LBB32031:
	mov	r2, #1
	mov	r3, #2
.LBE32031:
.LBE32030:
	add	r1, r5, #3488
	vstr.32	s0, [r1]
.LBB32034:
.LBB32032:
	mov	r0, r6
	strb	r2, [r5, #3480]
	strb	r9, [r5, #2932]
	strb	r3, [r5, #2956]
.LBE32032:
.LBE32034:
	vsub.f32	s18, s0, s18
.LVL19172:
.LBB32035:
.LBI32030:
.LBB32033:
	bl	applyBottomBacklight
.LVL19173:
.LBE32033:
.LBE32035:
	ldr	r10, [r5, #440]
.L18733:
	ldr	r2, [r5, #3500]
	sub	r1, r2, #1
	cmp	r1, #59
	bhi	.L18693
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
.L18693:
	mov	r2, #18
	mov	r3, #0
	str	r2, [r5, #3484]
	ldr	r2, [r5, #3492]
	str	r3, [r5, #3500]
	add	r2, r2, #1
	str	r2, [r5, #3492]
.LVL19174:
.LBB32036:
.LBI32036:
.LBB32037:
	mov	r1, #3
	mov	r2, #255
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL19175:
.LBE32037:
.LBE32036:
.LBB32038:
.LBI32038:
.LBB32039:
	add	r3, r6, #16384
	str	r3, [sp, #8]
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18695
.LVL19176:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL19177:
.L18695:
.LBE32039:
.LBE32038:
	mov	r0, r6
	bl	copyState
.LVL19178:
	mov	r0, r6
	bl	screenProjection
.LVL19179:
	mov	r9, #1
	mov	r3, #7
	mov	r1, #0
	mov	r2, #6
	mov	r0, r1
	str	r3, [sp, #4]
	str	r9, [sp]
	bl	C3D_AlphaBlend
.LVL19180:
	mov	r1, #0
	mov	r10, r1
.LBB32040:
	mov	fp, r10
.LVL19181:
.LBE32040:
	add	r3, r6, #20480
	ldrb	ip, [r3, #1616]	@ zero_extendqisi2
	add	r2, r6, #24576
	add	r0, r6, #28672
	str	ip, [sp, #24]
.LVL19182:
	ldrb	ip, [r2, #1464]	@ zero_extendqisi2
	strb	r1, [r3, #1616]
	strb	r1, [r2, #1464]
	str	r1, [r0, #544]
	ldr	r1, [sp, #8]
	str	ip, [sp, #28]
.LVL19183:
	strb	r9, [r1, #3416]
.LBB32056:
.LVL19184:
	str	r3, [sp, #32]
	str	r2, [sp, #36]
.LVL19185:
.L18707:
.LBB32041:
	mov	r0, r7
	mov	r1, r8
	ldr	r2, [r5, #3324]
	add	r9, r2, r10
.LVL19186:
.LBB32042:
	add	r3, r9, #20
	add	ip, r9, #36
.LVL19187:
.L18696:
	vldmia.32	r3!, {s14}
	vmov.f32	s15, s17
	vmla.f32	s15, s16, s14
	vstmia.32	r0!, {s15}
	vmov.f32	s15, s18
	vldr.32	s14, [r3, #12]
	vmla.f32	s15, s16, s14
	cmp	r3, ip
	vstmia.32	r1!, {s15}
	bne	.L18696
.LBE32042:
.LVL19188:
.LBB32043:
.LBI32043:
.LBB32044:
	vldr.32	s14, [r9, #20]
	vldr.32	s15, [r9, #32]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18697
	vldr.32	s14, [r9, #24]
	vldr.32	s15, [r9, #28]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18697
	vldr.32	s14, [r9, #36]
	vldr.32	s15, [r9, #40]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18697
	vldr.32	s14, [r9, #44]
	vldr.32	s15, [r9, #48]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18697
.LVL19189:
.LBE32044:
.LBE32043:
.LBB32045:
	vldr.32	s14, [sp, #64]
	vldr.32	s15, [sp, #52]
	vldr.32	s13, [sp, #76]
	vldr.32	s0, [sp, #48]
	vsub.f32	s20, s13, s14
	vsub.f32	s19, s15, s0
.LVL19190:
	vstr.32	s14, [sp, #12]	@ int
	bl	roundf
.LVL19191:
	vstr.32	s0, [sp, #20]	@ int
.LVL19192:
	vldr.32	s0, [sp, #12]
	bl	roundf
.LVL19193:
	vstr.32	s0, [sp, #16]	@ int
.LVL19194:
	vmov.f32	s0, s19
	bl	roundf
.LVL19195:
	vmov.f32	s15, s0
	vsub.f32	s13, s19, s15
	vldr.32	s21, .L18800+16
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s15, s19
	vmov.f32	s0, s20
	vstr.32	s15, [sp, #12]	@ int
.LVL19196:
	bl	roundf
.LVL19197:
	vsub.f32	s13, s20, s0
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s12, [sp, #20]	@ int
	vldr.32	s14, [sp, #16]	@ int
	vldr.32	s15, [sp, #12]	@ int
	vmovle.f32	s0, s20
.LVL19198:
	vadd.f32	s15, s12, s15
	vstr.32	s14, [sp, #68]
	vstr.32	s14, [sp, #64]
	vadd.f32	s14, s14, s0
	vstr.32	s12, [sp, #60]
	b	.L18801
.L18802:
	.align	2
.L18800:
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
.L18801:
	vstr.32	s12, [sp, #48]
	vstr.32	s15, [sp, #56]
	vstr.32	s15, [sp, #52]
	vstr.32	s14, [sp, #76]
	vstr.32	s14, [sp, #72]
.LVL19199:
.L18697:
.LBE32045:
	ldr	r1, [r9]
	cmp	r1, #-2147483648
	beq	.L18794
.LVL19200:
.LBB32046:
.LBI32046:
.LBB32047:
.LBE32047:
.LBE32046:
	ldr	r3, .L18800+20
.LBB32049:
.LBB32048:
	sub	r0, r1, #-2147483647
.LBE32048:
.LBE32049:
	cmp	r0, r3
	bls	.L18795
	cmp	r1, #0
	blt	.L18703
	add	r0, r6, #728
	bl	CtrTextures_acquire
.LVL19201:
	mov	r1, r0
.LVL19202:
.L18704:
	cmp	r1, #0
	beq	.L18701
	vldr.32	s15, [sp, #48]
	vldr.32	s14, [sp, #52]
	vsub.f32	s14, s14, s15
	vldr.32	s2, [r9, #12]
	vcmp.f32	s14, #0
	vldr.32	s0, [r9, #4]
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s15, s2, s0
	vdivne.f32	s15, s15, s14
.LVL19203:
	vldr.32	s14, .L18800+24
	vabs.f32	s15, s15
.LVL19204:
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
.LVL19205:
	cmp	r0, r3
	beq	.L18706
	mov	r0, r6
	str	r1, [sp, #12]
	str	r3, [sp, #16]
	bl	flushBatch
.LVL19206:
	ldr	r2, [sp, #8]
	ldr	r3, [sp, #16]
	ldr	r1, [sp, #12]
	strb	r3, [r2, #3416]
	vldr.32	s0, [r9, #4]
	vldr.32	s2, [r9, #12]
.LVL19207:
.L18706:
	add	r2, r9, #52
	vldr.32	s3, [r9, #16]
	vldr.32	s1, [r9, #8]
	mov	r3, r8
	str	r2, [sp]
	mov	r0, r6
	mov	r2, r7
	bl	emitPageTiles
.LVL19208:
.L18701:
.LBE32041:
	add	fp, fp, #1
.LVL19209:
	cmp	r4, fp
	add	r10, r10, #72
	bne	.L18707
.LBE32056:
	ldr	r3, [sp, #32]
	ldr	r2, [sp, #36]
	mov	r0, r6
	str	r3, [sp, #16]
	str	r2, [sp, #12]
	bl	flushBatch
.LVL19210:
	mov	r1, #0
	ldr	r3, [sp, #8]
	ldr	r2, [sp, #24]
	strb	r1, [r3, #3416]
	ldr	r3, [sp, #16]
	strb	r2, [r3, #1616]
	ldr	r3, [sp, #28]
	ldr	r2, [sp, #12]
	strb	r3, [r2, #1464]
.LBE32070:
.LBE32076:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
.LVL19211:
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL19212:
.L18674:
.LBB32077:
.LBB32071:
	ldr	r2, [r5, #3500]
	cmp	r2, #60
	addle	r2, r2, #1
	strle	r2, [r5, #3500]
	ldrb	r2, [r5, #3480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18679
	ldrb	r2, [r5, #469]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18680
	add	r0, r6, #15232
	ldr	r1, [r6, #112]
	add	r0, r0, #32
	bl	CtrDlglinger_noHold
.LVL19213:
	cmp	r0, #0
	beq	.L18790
	ldr	r3, [r5, #3484]
	sub	r3, r3, #1
	cmp	r3, #0
	str	r3, [r5, #3484]
	ldrgt	r3, [r5, #3496]
	addgt	r3, r3, #1
	strgt	r3, [r5, #3496]
.LVL19214:
	bgt	.L18672
.LVL19215:
.L18790:
.LBB32057:
.LBB32058:
	ldr	r10, [r5, #440]
.L18680:
.LBE32058:
.LBE32057:
.LVL19216:
.LBB32066:
.LBI32057:
.LBB32065:
	mov	r3, #0
.LBB32059:
.LBB32060:
	mov	r2, #255
.LBE32060:
.LBE32059:
	strb	r3, [r5, #3480]
	strb	r3, [r5, #2932]
	strb	r3, [r5, #2956]
.LVL19217:
.LBB32062:
.LBI32059:
.LBB32061:
	mov	r1, #3
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL19218:
.LBE32061:
.LBE32062:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	sub	r3, r3, #1
	cmp	r3, #1
	bhi	.L18683
.LVL19219:
.LBB32063:
.LBI32063:
.LBB32064:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18683
.LVL19220:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL19221:
.L18683:
.LBE32064:
.LBE32063:
	mov	r0, r6
	bl	applyBottomBacklight
.LVL19222:
.LBE32065:
.LBE32066:
.L18679:
.LBE32071:
.LBE32077:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18672
.LBB32078:
.LBB32079:
	ldrb	r3, [r5, #2501]	@ zero_extendqisi2
.LBE32079:
.LBE32078:
	ldrb	r8, [r5, #2932]	@ zero_extendqisi2
.LVL19223:
.LBB32088:
.LBI32078:
.LBB32080:
	cmp	r3, #0
	beq	.L18796
	ldrb	r3, [r5, #2520]	@ zero_extendqisi2
.LBE32080:
.LBE32088:
	ldr	r7, [r9, #4]
.LBB32089:
.LBB32081:
	cmp	r3, #0
	add	r3, r6, #14784
.LBE32081:
.LBE32089:
	ldr	r4, [r9, #8]
.LBB32090:
.LBB32082:
	add	fp, r3, #8
.LVL19224:
	bne	.L18797
	cmp	r8, #0
	beq	.L18713
	add	r2, r6, #20480
	ldr	r2, [r2, #348]
	ldr	r1, [r5, #2952]
	sub	r2, r2, r1
	cmp	r2, #600
	bcc	.L18714
.L18713:
	vldr.32	s16, [r3, #8]
.LVL19225:
.L18712:
	vldr.32	s14, .L18800+28
	vldr.32	s11, [fp, #12]
	vldr.32	s17, [fp, #8]
	vldr.32	s15, .L18800+32
	vsub.f32	s13, s14, s16
	vldr.32	s12, [fp, #4]
	vadd.f32	s17, s17, s14
	vadd.f32	s15, s11, s15
	vadd.f32	s13, s13, s17
	vsub.f32	s15, s15, s12
	vldr.32	s1, .L18800+48
	vldr.32	s0, .L18800+44
	vsub.f32	s10, s12, s14
	vdiv.f32	s0, s0, s13
	vdiv.f32	s1, s1, s15
	vsub.f32	s16, s16, s14
.LVL19226:
	vstr.32	s10, [sp, #12]	@ int
.LVL19227:
	vadd.f32	s18, s11, s14
.LVL19228:
	bl	fminf
.LVL19229:
	vldr.32	s14, .L18800+36
.LVL19230:
	vcmpe.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s10, [sp, #12]	@ int
	bgt	.L18715
	vldr.32	s14, .L18800+40
	vcmpe.f32	s14, s0
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s14, s0
.L18715:
.LVL19231:
	cmp	r8, #0
	beq	.L18791
.LVL19232:
	add	r3, r5, #2928
	vldr.32	s15, [r3, #12]
	vcmpe.f32	s17, s15
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18791
	add	r10, r6, #15232
	vldr.32	s6, .L18800+44
	vldr.32	s7, [r10, #4]
	vdiv.f32	s12, s6, s7
	vadd.f32	s9, s12, s15
	vcmpe.f32	s16, s9
	vmrs	APSR_nzcv, FPSCR
	bgt	.L18716
	vldr.32	s13, [r10]
	vcmpe.f32	s18, s13
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18716
	vldr.32	s5, .L18800+48
	vdiv.f32	s11, s5, s7
	vadd.f32	s8, s11, s13
	vcmpe.f32	s10, s8
	vmrs	APSR_nzcv, FPSCR
	bgt	.L18716
.LVL19233:
	vcmpe.f32	s7, s14
	vmrs	APSR_nzcv, FPSCR
	ble	.L18718
	vdiv.f32	s12, s6, s14
	vdiv.f32	s11, s5, s14
	vstr.32	s14, [r10, #4]
.LVL19234:
	vadd.f32	s9, s15, s12
	vadd.f32	s8, s13, s11
.LVL19235:
.L18718:
	vcmpe.f32	s17, s9
	mov	r3, #45
	vmrs	APSR_nzcv, FPSCR
	str	r3, [r5, #2936]
.LVL19236:
	vsubgt.f32	s15, s17, s12
	addgt	r3, r5, #2928
	vstrgt.32	s15, [r3, #12]
.L18719:
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	addmi	r3, r5, #2928
	vmovmi.f32	s15, s16
	vstrmi.32	s16, [r3, #12]
.L18721:
	vcmpe.f32	s18, s8
	vmrs	APSR_nzcv, FPSCR
	vsubgt.f32	s13, s18, s11
	vstrgt.32	s13, [r10]
.LVL19237:
.L18723:
	vcmpe.f32	s10, s13
	vmrs	APSR_nzcv, FPSCR
	vstrmi.32	s10, [r10]
	vmovmi.f32	s13, s10
.L18725:
	vmov	s14, r7	@ int
.LVL19238:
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
.LVL19239:
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18739
	bl	floorf
.LVL19240:
	vmov.f32	s17, s0
.LVL19241:
.L18727:
	vcmpe.f32	s16, #0
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18740
	vmov.f32	s0, s16
	bl	floorf
.LVL19242:
.L18728:
.LBE32082:
.LBE32090:
.LBB32091:
.LBB32092:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
.LBE32092:
.LBE32091:
.LBB32095:
.LBB32083:
	add	r3, r5, #2928
	vstr.32	s17, [r3, #12]
	vstr.32	s0, [r10]
.LBE32083:
.LBE32095:
.LVL19243:
.LBB32096:
.LBI32091:
.LBB32093:
	beq	.L18730
.LVL19244:
.L18729:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL19245:
.L18730:
.LBE32093:
.LBE32096:
	mov	r3, #0
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	cmp	r1, #0
	orrle	r8, r8, #1
.LVL19246:
	cmp	r8, #0
	beq	.L18672
.L18734:
	mov	r3, #1
	add	r2, r6, #15232
	lsl	r3, r3, r1
	vldr.32	s14, [r2, #4]
	vldr.32	s13, .L18803
	vmov	s15, r3	@ int
	vcmpe.f32	s14, s13
	vcvt.f32.s32	s15, s15
.LVL19247:
	add	r5, r5, #2928
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s14, s15, s14
.LVL19248:
	vldr.32	s0, [r5, #12]
	vldr.32	s5, .L18803+4
	vldr.32	s1, [r2]
	vldr.32	s3, .L18803+8
	vldr.32	s2, .L18803+12
	ldr	r2, .L18803+28
.LVL19249:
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
.LVL19250:
	b	.L18672
.LVL19251:
.L18688:
.LBB32097:
.LBB32072:
	vsub.f32	s10, s10, s8
	vldr.32	s15, .L18803+12
	vldr.32	s13, .L18803+16
	vmla.f32	s15, s10, s16
	vnmls.f32	s14, s15, s13
	vmov.f32	s0, s14
.LVL19252:
	bl	floorf
.LVL19253:
	vmov.f32	s17, s0
.LVL19254:
	b	.L18689
.LVL19255:
.L18795:
.LBB32067:
.LBB32055:
.LBB32050:
	ldr	r3, .L18803+32
	ldrb	r3, [r3]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18701
	mov	r3, #1
	ldr	r2, .L18803+32
	ldr	r0, .L18803+36
	strb	r3, [r2]
	bl	logWarn
.LVL19256:
	b	.L18701
.L18703:
.LBE32050:
	sxth	r1, r1
	mov	r0, r6
	bl	surfaceSpritePage
.LVL19257:
	mov	r1, r0
	b	.L18704
.L18794:
.LVL19258:
.LBB32051:
.LBI32051:
.LBB32052:
	vldr.32	s3, .L18803+16
.LBE32052:
.LBE32051:
	add	r2, r9, #52
.LVL19259:
.LBB32054:
.LBB32053:
	add	r1, r6, #15808
	str	r2, [sp]
	mov	r3, r8
	mov	r2, r7
.LVL19260:
	mov	r0, r6
	vmov.f32	s2, s3
	vmov.f32	s1, s3
	vmov.f32	s0, s3
	add	r1, r1, #56
	bl	emitQuad
.LVL19261:
.LBE32053:
.LBE32054:
	b	.L18701
.LVL19262:
.L18793:
.LBE32055:
.LBE32067:
	add	r9, r5, #3488
	vldr.32	s14, [r9]
	vadd.f32	s13, s14, s19
	vcmpe.f32	s13, s15
	vmrs	APSR_nzcv, FPSCR
	ble	.L18798
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L18803+16
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL19263:
	vstr.32	s0, [r9]
	vsub.f32	s18, s0, s18
.LVL19264:
	b	.L18733
.LVL19265:
.L18785:
	vldr.32	s16, .L18803+16
	b	.L18684
.LVL19266:
.L18797:
.LBE32072:
.LBE32097:
.LBB32098:
.LBB32084:
	add	fp, r3, #28
.LVL19267:
	add	r3, r6, #20480
	ldr	r3, [r3, #348]
	str	r3, [r5, #2952]
	add	r3, r5, #2512
	vldr.32	s16, [r3, #12]
	b	.L18712
.LVL19268:
.L18798:
.LBE32084:
.LBE32098:
.LBB32099:
.LBB32073:
	vsub.f32	s18, s14, s0
.LVL19269:
	b	.L18733
.LVL19270:
.L18791:
	add	r10, r6, #15232
.L18716:
.LVL19271:
.LBE32073:
.LBE32099:
.LBB32100:
.LBB32085:
	mov	r3, #1
	vldr.32	s11, .L18803+12
	vldr.32	s15, .L18803+8
	strb	r3, [r5, #2932]
	vstr.32	s14, [r10, #4]
	vldr.32	s13, .L18803+20
	vdiv.f32	s12, s11, s14
	vdiv.f32	s11, s15, s14
	vldr.32	s15, [fp]
	vsub.f32	s15, s15, s13
	add	r3, r5, #2928
	vstr.32	s15, [r3, #12]
	vldr.32	s8, .L18803+24
	vldr.32	s13, [fp, #4]
	vsub.f32	s13, s13, s8
	vadd.f32	s9, s15, s12
	vstr.32	s13, [r10]
	vadd.f32	s8, s13, s11
	b	.L18718
.LVL19272:
.L18796:
	cmp	r8, #0
	beq	.L18709
	ldr	r2, [r5, #2936]
	sub	r2, r2, #1
	cmp	r2, #0
	str	r2, [r5, #2936]
.LVL19273:
	strble	r3, [r5, #2932]
	ble	.L18709
.L18710:
.LVL19274:
.LBE32085:
.LBE32100:
.LBB32101:
.LBB32094:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18729
.LVL19275:
.LBE32094:
.LBE32101:
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	b	.L18734
.LVL19276:
.L18709:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
	cmp	r3, #1
	bls	.L18799
	ldr	r3, [r5, #2968]
	add	r3, r3, #1
	str	r3, [r5, #2968]
	b	.L18672
.LVL19277:
.L18740:
.LBB32102:
.LBB32086:
	vldr.32	s0, .L18803+4
	b	.L18728
.LVL19278:
.L18739:
	vldr.32	s17, .L18803+4
.LVL19279:
	b	.L18727
.LVL19280:
.L18799:
.LBE32086:
.LBE32102:
.LBB32103:
.LBI32103:
.LBB32104:
	add	r2, r6, #16384
	ldrb	r2, [r2, #3580]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18732
.LVL19281:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL19282:
.LBE32104:
.LBE32103:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
.LVL19283:
.L18732:
	ldr	r2, [r5, #2964]
	add	r3, r3, #1
	add	r2, r2, #1
	strb	r3, [r5, #2956]
	str	r2, [r5, #2964]
	b	.L18672
.LVL19284:
.L18714:
.LBB32105:
.LBB32087:
	mov	r3, #45
	str	r3, [r5, #2936]
	b	.L18710
.L18804:
	.align	2
.L18803:
	.word	1065353216
	.word	0
	.word	1131413504
	.word	1134559232
	.word	1056964608
	.word	1113587712
	.word	1105199104
	.word	.LC10
	.word	logged_.90
	.word	.LC470
.LBE32087:
.LBE32105:
.LFE1053:
	.size	presentBottom, .-presentBottom
@@ new ordinary
emitQuad:
.LVL16240:
.LFB486:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL16241:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL16242:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L16046
.LVL16243:
.L16024:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L16026
	mov	r0, r5
.LVL16244:
	bl	transparentDrawIsNoop
.LVL16245:
	cmp	r0, #0
	bne	.L16023
.L16026:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L16027
	mov	r0, r5
	bl	recordingSurface
.LVL16246:
	cmp	r0, #0
	beq	.L16029
.LBB28296:
	ldr	r3, .L16051+12
	ldrb	r2, [r3, #1947]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16047
.LVL16247:
.L16023:
.LBE28296:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL16248:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL16249:
.L16027:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL16250:
	cmp	r0, #0
	bne	.L16023
	mov	r0, r5
	bl	recordingSurface
.LVL16251:
	subs	r1, r0, #0
	beq	.L16029
	vldr.32	s3, .L16051
.LVL16252:
	mov	r3, r7
	mov	r0, r5
.LVL16253:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL16254:
	vmov.f32	s1, s3
.LVL16255:
	vmov.f32	s0, s3
.LVL16256:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL16257:
	b	.L16023
.LVL16258:
.L16029:
	vldr.32	s15, .L16051+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L16048
.L16030:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL16259:
	mov	r2, #6
	bl	reserveBatch
.LVL16260:
	subs	r3, r0, #0
	beq	.L16023
.LBB28297:
.LBI28297:
.LBB28298:
	ldr	r2, .L16051+16
	ldrb	r2, [r2]	@ zero_extendqisi2
.LBE28298:
.LBE28297:
	tst	r2, #1
	bne	.L16049
.LVL16261:
.L16031:
	add	r5, r5, #12288
.LVL16262:
	ldr	r2, [r5, #584]	@ float
.LVL16263:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL16264:
	ldr	r0, [r4]	@ unaligned
.LVL16265:
.LBB28299:
.LBI28299:
.LBB28300:
	vstr.32	s18, [r3, #12]
.LVL16266:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL16267:
.LBE28300:
.LBE28299:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL16268:
	ldr	lr, [r4, #4]	@ unaligned
.LVL16269:
.LBB28301:
.LBI28301:
.LBB28302:
	vstr.32	s19, [r3, #36]
.LVL16270:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL16271:
.LBE28302:
.LBE28301:
	ldr	ip, [r6, #8]	@ float
.LVL16272:
	ldr	lr, [r7, #8]	@ float
.LVL16273:
	ldr	r1, [r4, #8]	@ unaligned
.LVL16274:
.LBB28303:
.LBI28303:
.LBB28304:
	vstr.32	s19, [r3, #60]
.LVL16275:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE28304:
.LBE28303:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL16276:
.LBB28306:
.LBB28305:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL16277:
.LBE28305:
.LBE28306:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L16050
	ldr	lr, [r6]	@ float
.LVL16278:
	ldr	r4, [r7]	@ float
.LVL16279:
.LBB28307:
.LBI28307:
.LBB28308:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL16280:
.LBE28308:
.LBE28307:
	ldr	r0, [r6, #8]	@ float
.LVL16281:
	ldr	lr, [r7, #8]	@ float
.LVL16282:
.LBB28309:
.LBI28309:
.LBB28310:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL16283:
.LBE28310:
.LBE28309:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL16284:
.LBB28311:
.LBI28311:
.LBB28312:
	vstr.32	s18, [r3, #132]
.LVL16285:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL16286:
.LBE28312:
.LBE28311:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL16287:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL16288:
.L16046:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L16024
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L16024
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL16289:
	cmp	r1, #0
	bne	.L16024
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL16290:
	b	.L16023
.LVL16291:
.L16048:
	vldr.32	s15, .L16051+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L16030
.LVL16292:
.L16050:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL16293:
.LBB28313:
.LBI28313:
.LBB28314:
	vstr.32	s18, [r3, #84]
.LVL16294:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL16295:
.LBE28314:
.LBE28313:
	b	.L16023
.LVL16296:
.L16049:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL16297:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL16298:
	ldr	r3, [sp, #12]
	b	.L16031
.LVL16299:
.L16047:
.LBB28315:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L16051+20
.LVL16300:
	strb	r2, [r3, #1947]
.LBE28315:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL16301:
.LBB28316:
	b	logWarn
.LVL16302:
.L16052:
	.align	2
.L16051:
	.word	0
	.word	981467136
	.word	1065353216
	.word	.LANCHOR12
	.word	.LANCHOR6
	.word	.LC466
.LBE28316:
.LFE486:
	.size	emitQuad, .-emitQuad
flushBatch:
.LVL9271:
.LFB442:
	@ args = 0, pretend = 0, frame = 368
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11}
	add	fp, r0, #12288
	ldr	r3, [fp, #3608]
	sub	sp, sp, #436
	str	r3, [sp, #104]
	ldrb	r3, [fp, #3832]	@ zero_extendqisi2
	mov	r10, r0
	cmp	r3, #0
	ldr	r5, [fp, #3604]
	ldr	r7, [fp, #3644]
	bne	.L9542
.LVL9272:
.L9180:
	ldr	r3, [sp, #104]
	subs	r3, r5, r3
.LVL9273:
	str	r3, [sp, #64]
	beq	.L9210
	cmp	r7, #0
	beq	.L9210
	add	r2, r10, #28672
	ldrb	r3, [r2, #936]	@ zero_extendqisi2
.LVL9274:
	str	r2, [sp, #100]
	cmp	r3, #0
	beq	.L9213
	add	r8, r10, #20480
	ldr	r2, [r2, #932]
	ldr	r3, [r8, #348]
	cmp	r2, r3
	beq	.L9543
.L9213:
	ldr	r3, .L9577+12
	ldr	r3, [r3]
	cmp	r3, #0
	beq	.L9249
	ldr	r4, .L9577+16
	ldr	r5, .L9577+20
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	add	r9, r10, #16384
	bls	.L9250
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9251
.L9249:
.LBB19442:
	ldr	r3, .L9577+44
	ldrb	r2, [r3, #-1189]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L9544
.L9252:
.LBE19442:
.LBB19443:
.LBB19444:
	mov	r2, #0
	mov	r3, #1
.LBE19444:
.LBE19443:
	ldr	r1, [fp, #3604]
.LBB19447:
.LBB19445:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
.LBE19445:
.LBE19447:
	str	r1, [fp, #3608]
.LVL9275:
.LBB19448:
.LBI19443:
.LBB19446:
	ldr	r1, [fp, #3644]
	cmp	r0, r2
	str	r1, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
.LBE19446:
.LBE19448:
.LBB19449:
.LBB19450:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
.LVL9276:
.L9179:
.LBE19450:
.LBE19449:
	add	sp, sp, #436
	@ sp needed
	vldm	sp!, {d8-d11}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL9277:
.L9251:
.LBB19454:
.LBI19454:
.LBB19455:
.LBB19456:
.LBI19456:
.LBB19457:
	add	r3, r10, #20480
	ldr	r1, [r3, #356]
	ldr	r2, [r3, #348]
	cmp	r1, r2
.LVL9278:
	ldreq	r6, [r3, #352]
	movne	r6, #9
	addeq	r6, r6, #9
	bl	CtrGpu_queueCapacity
.LVL9279:
.LBE19457:
.LBE19456:
	cmp	r0, r6
	bcs	.L9545
.L9255:
.LBB19458:
	ldr	r3, .L9577+44
	ldrb	r2, [r3, #-1188]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L9546
.L9259:
.LBE19458:
.LVL9280:
.LBB19459:
.LBI19459:
.LBB19460:
	mov	r0, r10
	add	r1, sp, #272
	bl	endFrameEarly
.LVL9281:
	mov	r0, r10
	add	r1, sp, #272
	bl	resumeFrame
.LVL9282:
.L9250:
.LBE19460:
.LBE19459:
.LBE19455:
.LBE19454:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	CtrDrawpath_batch
.LVL9283:
	cmp	r0, #0
	bne	.L9260
	ldr	r3, [sp, #100]
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9547
	add	r8, r10, #20480
	ldrb	r3, [r8, #2320]	@ zero_extendqisi2
	sub	r2, r3, #1
	cmp	r3, #4
	cmpne	r2, #1
	bls	.L9548
	mov	r0, r10
	bl	prophecyBatches
.LVL9284:
	cmp	r0, #0
	bne	.L9549
	ldrb	r3, [r8, #1639]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9550
	ldrb	r3, [r8, #2160]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9551
	ldrb	r4, [r8, #2280]	@ zero_extendqisi2
	cmp	r4, #0
	bne	.L9552
	ldrb	r5, [r8, #2401]	@ zero_extendqisi2
	cmp	r5, #0
	bne	.L9553
	ldr	r3, [fp, #3660]
	cmp	r3, #1
	bhi	.L9554
	ldr	r3, [sp, #100]
.LBB19470:
.LBB19471:
	ldr	r7, [fp, #3644]
.LBE19471:
.LBE19470:
	ldr	r3, [r3, #564]
	str	r3, [sp, #72]
	cmp	r3, #0
.LBB19745:
.LBB19746:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBE19746:
.LBE19745:
	beq	.L9320
.LVL9285:
.LBB19922:
.LBI19922:
.LBB19923:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB19924:
.LBB19925:
	ldr	r2, [r7, #12]
.LBE19925:
.LBE19924:
	lsrne	r3, r3, #5
.LVL9286:
.LBB19928:
.LBI19924:
.LBB19926:
	rsb	r3, r3, #0
.LVL9287:
	and	r3, r3, #6
.LVL9288:
	bic	r2, r2, #6
	orr	r2, r2, r3
.LBE19926:
.LBE19928:
.LBB19929:
.LBB19930:
	ldr	r1, [sp, #72]
.LBE19930:
.LBE19929:
.LBB19932:
.LBB19927:
	str	r2, [r7, #12]
.LVL9289:
.LBE19927:
.LBE19932:
.LBB19933:
.LBI19929:
.LBB19931:
	ldr	r2, [r1, #12]
	add	r4, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	add	r6, r10, #16000
	str	r5, [sp, #80]
	add	r5, r10, #16064
	str	r4, [sp, #68]
	str	r4, [sp, #76]
	str	r3, [r1, #12]
.LVL9290:
.LBE19931:
.LBE19933:
.LBB19934:
	add	r6, r6, #60
	add	r5, r5, #12
.LVL9291:
.L9323:
	mov	ip, r4
	ldr	lr, [r6, #4]!
	add	r4, r4, #20
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
	cmp	r6, r5
	str	r3, [ip]
	bne	.L9323
.LBE19934:
.LBB19935:
.LBB19936:
	mov	r3, #0
	str	r3, [sp, #288]
	mov	r3, #512
.LBE19936:
.LBE19935:
	add	r4, r10, #24576
.LBB19940:
.LBB19937:
	str	r3, [sp, #276]
.LBE19937:
.LBE19940:
	ldrb	r3, [r4, #1464]	@ zero_extendqisi2
.LBB19941:
.LBB19942:
	mov	r2, #4
.LBE19942:
.LBE19941:
	cmp	r3, #2
.LBB19945:
.LBB19946:
	ldr	r3, .L9577+24
	add	r1, sp, #272
	strh	r3, [r1]	@ movhi
.LBE19946:
.LBE19945:
.LBB19948:
.LBB19949:
	movne	r3, #3
.LBE19949:
.LBE19948:
.LBB19950:
.LBB19951:
	addeq	r1, sp, #280
	addeq	r1, r1, #2
.LBE19951:
.LBE19950:
.LBB19954:
.LBB19943:
	str	r2, [sp, #280]
.LBE19943:
.LBE19954:
.LBB19955:
.LBB19952:
	strheq	r2, [r1]	@ movhi
	add	r2, sp, #272
	strh	r3, [r2, #2]	@ movhi
.LBE19952:
.LBE19955:
.LBB19956:
.LBB19957:
	ldrb	r3, [r4, #1477]	@ zero_extendqisi2
	add	r2, r2, #2
	cmp	r3, #0
.LBE19957:
.LBE19956:
.LBB19982:
.LBB19938:
	ldr	r5, [sp, #80]
.LBE19938:
.LBE19982:
.LVL9292:
.LBB19983:
.LBI19935:
.LBB19939:
.LBE19939:
.LBE19983:
.LBB19984:
.LBI19945:
.LBB19947:
.LBE19947:
.LBE19984:
.LBB19985:
.LBI19941:
.LBB19944:
.LBE19944:
.LBE19985:
.LBB19986:
.LBI19986:
.LBB19987:
.LBE19987:
.LBE19986:
.LBB19988:
.LBI19950:
.LBB19953:
.LBE19953:
.LBE19988:
.LBB19989:
.LBI19956:
.LBB19980:
	beq	.L9325
	mov	r0, r10
	bl	palWeightNow
.LVL9293:
	mov	r3, #0
	ldr	r1, [r4, #1468]
	add	r2, r4, #1472
	cmp	r1, #255
	vstr.32	s0, [r2, #8]
	vmov.f32	s15, s0
	strb	r3, [r4, #1477]
	bhi	.L9325
.LBB19958:
.LVL9294:
.LBB19959:
.LBI19959:
.LBB19960:
	vcmp.f32	s0, #0
.LBE19960:
.LBE19959:
	mov	r3, #12
.LBB19974:
.LBB19969:
	vmrs	APSR_nzcv, FPSCR
.LBE19969:
.LBE19974:
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldrb	r3, [r3, #204]	@ zero_extendqisi2
.LBB19975:
.LBB19970:
	bls	.L9527
.LVL9295:
.LBB19961:
.LBI19961:
.LBB19962:
	vldr.32	s14, .L9577
	vcmp.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L9528
	vldr.32	s13, .L9577+4
	vldr.32	s14, .L9577+8
	vmla.f32	s14, s0, s13
	vcvt.u32.f32	s14, s14
	vstr.32	s14, [sp, #80]	@ int
	ldrb	r5, [sp, #80]	@ zero_extendqisi2
.LVL9296:
.LBE19962:
.LBE19961:
.LBE19970:
.LBE19975:
	cmp	r5, r3
	beq	.L9330
.LVL9297:
.L9358:
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldr	r0, [r3, #208]
	ldr	r2, [r8, #348]
	add	r0, r0, #30
	cmp	r0, r2
	addhi	r0, r2, #60
	strhi	r0, [r3, #212]
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	str	r2, [r3, #208]
	strb	r5, [r3, #204]
.L9325:
.LBE19958:
	add	r4, r4, #1472
	vldr.32	s15, [r4, #8]
.LVL9298:
.LBE19980:
.LBE19989:
.LBB19990:
.LBI19990:
.LBB19991:
	vcmp.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	bls	.L9332
.LVL9299:
.LBB19992:
.LBI19992:
.LBB19993:
	vldr.32	s14, .L9577
	vcmp.f32	s15, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L9334
.LVL9300:
.L9330:
	vldr.32	s13, .L9577+4
	vldr.32	s14, .L9577+8
	vmla.f32	s14, s15, s13
.LBE19993:
.LBE19992:
.LBE19991:
.LBE19990:
	vcvt.u32.f32	s15, s14
.LVL9301:
	vmov	r3, s15	@ int
	lsl	r3, r3, #24
.LVL9302:
.L9359:
.LBB19994:
.LBI19994:
.LBB19995:
.LBE19995:
.LBE19994:
	ldr	r8, [sp, #68]
	add	r6, sp, #292
.LBB19997:
.LBB19996:
	str	r3, [sp, #284]
.LVL9303:
.LBE19996:
.LBE19997:
	ldmia	r8!, {r0, r1, r2, r3}
	stmia	r6!, {r0, r1, r2, r3}
	ldr	r3, [r8]
	add	r4, sp, #312
	str	r3, [r6]
.LVL9304:
.LBB19998:
.LBI19998:
.LBB19999:
	ldr	r3, .L9577+108
.LBE19999:
.LBE19998:
	add	r5, sp, #172
.LBB20001:
.LBB20000:
	str	r3, [sp, #292]
.LVL9305:
.LBE20000:
.LBE20001:
	ldmia	r5!, {r0, r1, r2, r3}
	stmia	r4!, {r0, r1, r2, r3}
	ldr	r3, [r5]
	add	ip, sp, #332
	add	lr, sp, #192
	str	r3, [r4]
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
.LBB20002:
.LBB20003:
.LBB20004:
.LBB20005:
	mov	r4, #1
.LBE20005:
.LBE20004:
.LBE20003:
.LBE20002:
	str	r3, [ip]
	ldr	r5, [sp, #100]
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL9306:
	mov	r3, r5
	ldr	lr, [r3, #580]	@ float
.LVL9307:
	add	r3, r3, #540
	ldrsb	r3, [r3]
.LVL9308:
.LBB20013:
.LBB20010:
	ldr	r2, .L9577+128
.LBB20008:
.LBB20006:
	ldr	ip, .L9577+124
.LBE20006:
.LBE20008:
.LBE20010:
.LBE20013:
	mov	r1, r7
	ldr	r6, [r5, #572]	@ float
	ldr	r7, [r5, #568]	@ float
.LVL9309:
	ldr	r5, [r5, #576]	@ float
.LVL9310:
.LBB20014:
.LBI20002:
.LBB20011:
.LBB20009:
.LBI20004:
.LBB20007:
	strb	r4, [ip, r3]
.LVL9311:
.LBE20007:
.LBE20009:
.LBE20011:
.LBE20014:
	mov	r0, #0
.LBB20015:
.LBB20012:
	add	r3, r2, r3, lsl #4
.LVL9312:
	str	r5, [r3, #4]	@ float
	str	r7, [r3, #12]	@ float
	str	r6, [r3, #8]	@ float
	str	lr, [r3]	@ float
.LVL9313:
.LBE20012:
.LBE20015:
	bl	C3D_TexBind
.LVL9314:
	mov	r0, r4
	ldr	r1, [sp, #72]
	bl	C3D_TexBind
.LVL9315:
.LBB20016:
	mov	r4, #0
	add	r5, sp, #272
.LVL9316:
.L9336:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9317:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9318:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL9319:
	bne	.L9336
.LBE20016:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9337
.LVL9320:
.LBB20017:
.LBI20017:
.LBB20018:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9337
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L9555
.LVL9321:
.L9337:
.LBE20018:
.LBE20017:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL9322:
.L9338:
.LBB20019:
	mov	r4, #0
.LVL9323:
	ldr	r5, [sp, #76]
.LVL9324:
.L9339:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9325:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9326:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL9327:
	bne	.L9339
.LVL9328:
.L9540:
.LBE20019:
	mov	r4, #0
	ldr	r3, .L9577+60
	ldr	r0, [fp, #3768]
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
	bl	C3D_BindProgram
.LVL9329:
	strb	r4, [r9, #3209]
.L9260:
.LBE19923:
.LBE19922:
	mov	r2, #1
	ldr	r3, [r9, #3512]
	strb	r2, [r9, #3540]
	cmp	r3, #0
	ldrge	r1, [r9, #3420]
	addge	r3, r3, r3, lsl #5
	addge	r3, r1, r3, lsl #3
	strb	r2, [r9, #3552]
	strbge	r2, [r3, #41]
.LBB20022:
.LBB20023:
	mov	r2, #1
	mov	r1, #0
.LBE20023:
.LBE20022:
	ldr	r3, [fp, #3604]
	ldr	r0, [sp, #100]
	str	r3, [fp, #3608]
	ldr	r3, [r0, #784]
	add	r3, r3, r2
	str	r3, [r0, #784]
.LVL9330:
.LBB20025:
.LBI20022:
.LBB20024:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
	ldr	r3, [fp, #3644]
	cmp	r0, r1
	str	r3, [fp, #3648]
	str	r2, [fp, #3660]
	strb	r2, [fp, #3664]
	strb	r1, [fp, #3772]
.LBE20024:
.LBE20025:
.LBB20026:
.LBB19451:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L9179
.LVL9331:
.L9210:
.LBE19451:
.LBE20026:
.LBB20027:
.LBB19452:
	mov	r2, #0
	mov	r3, #1
.LVL9332:
	ldrb	r1, [fp, #3630]	@ zero_extendqisi2
.LBE19452:
.LBE20027:
	str	r5, [fp, #3608]
.LVL9333:
.LBB20028:
.LBI19449:
.LBB19453:
	cmp	r1, r2
	str	r7, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L9179
.LVL9334:
.L9542:
.LBE19453:
.LBE20028:
.LBB20029:
.LBI20029:
.LBB20030:
	mov	ip, #0
	add	r2, fp, #3616
	strb	ip, [fp, #3832]
.LVL9335:
	ldrh	r2, [r2, #13]	@ unaligned
	add	r1, r0, #15936
	str	r2, [sp, #128]
	mov	r2, r1
	add	lr, r0, #28672
	ldr	r0, [fp, #3660]
.LVL9336:
	ldr	r2, [r2, #8]	@ unaligned
	str	r0, [sp, #108]
.LVL9337:
	ldrb	r0, [fp, #3664]	@ zero_extendqisi2
	str	r1, [sp, #116]
	str	r0, [sp, #120]
	ldrb	r0, [fp, #3772]	@ zero_extendqisi2
	add	r3, sp, #272
	str	r0, [sp, #124]
	ldr	r0, [r1]	@ unaligned
	ldr	r1, [r1, #4]	@ unaligned
	ldr	r4, [fp, #3836]
	ldr	r6, [fp, #3840]
	str	r3, [sp, #132]
	stmia	r3!, {r0, r1, r2}
.LVL9338:
	ldr	r3, [lr, #564]
	cmp	r4, #1
	str	lr, [sp, #100]
	str	r6, [sp, #96]
	str	r3, [sp, #112]
.LVL9339:
	bls	.L9181
.LBB20031:
.LVL9340:
	cmp	r6, ip
	beq	.L9183
	add	r8, r10, #16192
	add	r8, r8, #8
.LVL9341:
	str	r7, [sp, #80]
.LBB20032:
.LBB20033:
	mov	r6, ip
	mov	r7, r8
	mov	r9, r5
	add	r3, r10, #19200
.LVL9342:
	str	r3, [sp, #88]
	ldrb	r2, [r8, #16]	@ zero_extendqisi2
.LBB20034:
.LBB20035:
	add	r3, r10, #16384
.LBE20035:
.LBE20034:
.LBE20033:
.LBE20032:
	str	ip, [sp, #84]
.LBB20058:
.LBB20055:
.LBB20050:
.LBB20045:
	str	r3, [sp, #92]
	str	r4, [sp, #76]
.LVL9343:
.L9184:
.LBE20045:
.LBE20050:
	cmp	r2, r6
	bls	.L9556
.L9201:
	ldr	r0, [r8, #4]!
.LVL9344:
.LBB20051:
.LBI20034:
.LBB20046:
	ldrb	r1, [r0, #4]	@ zero_extendqisi2
	and	r1, r1, #15
.LVL9345:
	add	r3, r1, #15
	and	r3, r3, #15
	cmp	r3, #2
	bls	.L9538
	cmp	r1, #12
	beq	.L9538
	ands	r3, r1, #11
	bne	.L9534
	ldr	r5, [r0]
	cmp	r5, #0
	beq	.L9534
.LBE20046:
.LBE20051:
	ldr	ip, [fp, #3852]
.LBB20052:
.LBB20047:
	ldr	lr, [ip, #20]
	ldr	r2, [ip, #24]
	mul	lr, r2, lr
.LVL9346:
.LBB20036:
	cmp	lr, #0
	ble	.L9534
	ldr	r2, [ip, #28]
	b	.L9190
.L9578:
	.align	2
.L9577:
	.word	1065353216
	.word	1132396544
	.word	1056964608
	.word	gpuCmdBuf
	.word	gpuCmdBufOffset
	.word	gpuCmdBufSize
	.word	3651
	.word	-1030792151
	.word	.LC298
	.word	.LC306
	.word	.LC302
	.word	.LANCHOR12
	.word	.LC297
	.word	921140
	.word	3892
	.word	__C3D_Context
	.word	921155
	.word	983295
	.word	-8355712
	.word	.LC293
	.word	.LC300
	.word	.LC305
	.word	.LC291
	.word	.LC292
	.word	.LC299
	.word	.LC304
	.word	.LC307
	.word	983055
	.word	196611
	.word	6227188
	.word	65540
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	-831624408
	.word	1315859240
	.word	.LC96
	.word	.LC294
	.word	.LC295
	.word	.LC296
	.word	.LC301
	.word	65537
	.word	5505108
	.word	15663343
.LVL9347:
.L9557:
	add	r3, r3, #1
.LVL9348:
	cmp	lr, r3
	add	r2, r2, #60
	beq	.L9534
.LVL9349:
.L9190:
	cmp	r0, r2
	bne	.L9557
.LBE20036:
.LVL9350:
	ldr	r2, [r10, #736]
.LBB20037:
	mov	r4, #0
.LBE20037:
	sub	r2, ip, r2
	ldr	ip, .L9577+28
	asr	r2, r2, #2
	mul	r2, ip, r2
.LVL9351:
.LBB20040:
	ldrh	ip, [r0, #8]
	ldrh	lr, [r0, #10]
.LVL9352:
	str	ip, [sp, #64]
	ldr	ip, [sp, #88]
	str	r0, [sp, #68]
	add	ip, ip, #68
	str	r5, [sp, #72]
	b	.L9193
.LVL9353:
.L9191:
	add	r4, r4, #1
.LVL9354:
	cmp	r4, #16
	add	ip, ip, #20
	beq	.L9558
.LVL9355:
.L9193:
.LBB20038:
.LBE20038:
.LBB20039:
	ldr	r0, [ip]
	cmp	r2, r0
	bne	.L9191
	ldr	r0, [ip, #4]
	cmp	r0, r3
	bne	.L9191
	ldr	r0, [ip, #8]
	cmp	r0, r1
	bne	.L9191
	ldrh	r0, [ip, #12]
	cmp	r0, lr
	bne	.L9191
	ldrh	r0, [ip, #14]
	ldr	r5, [sp, #64]
	cmp	r0, r5
	bne	.L9191
.LVL9356:
	add	r3, r4, r4, lsl #2
.LVL9357:
	add	r3, r10, r3, lsl #2
	add	r3, r3, #19200
	ldrb	ip, [r3, #84]	@ zero_extendqisi2
	b	.L9192
.LVL9358:
.L9534:
.LBE20039:
.LBE20040:
.LBE20047:
.LBE20052:
.LBE20055:
.LBE20058:
.LBE20031:
.LBB20061:
	ldr	r3, .L9577+44
	mov	r5, r9
	ldrb	r2, [r3, #-1190]	@ zero_extendqisi2
	ldr	r4, [sp, #76]
	cmp	r2, #0
	ldr	r7, [sp, #80]
.LBE20061:
.LBB20062:
	bne	.L9183
	mov	r2, #1
	mov	r1, r4
	ldr	r0, .L9577+32
	strb	r2, [r3, #-1190]
	bl	logWarn
.LVL9359:
.LBE20062:
	ldr	r3, [fp, #3840]
.LBB20063:
	ldr	r4, [fp, #3836]
.LBE20063:
	str	r3, [sp, #96]
.L9181:
.LBB20064:
.LVL9360:
	cmp	r4, #0
	beq	.L9208
.LVL9361:
.L9183:
	mov	r4, #0
	ldr	r2, [sp, #96]
.L9209:
.LVL9362:
	mov	r1, #0
	mov	r0, r10
	bl	addHoldDraw
.LVL9363:
	ldr	r3, [fp, #3836]
	add	r4, r4, #1
.LVL9364:
	cmp	r4, r3
.LBE20064:
	ldr	r2, [fp, #3840]
.LBB20065:
	bcc	.L9209
	str	r2, [sp, #96]
.LVL9365:
.L9208:
.LBE20065:
	mov	r0, r10
	ldr	r1, [sp, #96]
	ldr	r2, [fp, #3844]
	bl	addHoldDraw
.LVL9366:
	mov	r2, #0
	str	r2, [fp, #3836]
	str	r2, [fp, #3840]
	str	r2, [fp, #3844]
	ldr	r2, [sp, #104]
	ldr	r1, [sp, #112]
	str	r2, [fp, #3608]
	ldr	r2, [sp, #100]
	ldr	r3, [sp, #132]
	str	r5, [fp, #3604]
	str	r7, [fp, #3644]
	str	r1, [r2, #564]
	ldmia	r3!, {r0, r1, r2}
	ldr	r3, [sp, #116]
	add	ip, fp, #3616
	str	r0, [r3]	@ unaligned
	str	r1, [r3, #4]	@ unaligned
	str	r2, [r3, #8]	@ unaligned
	ldr	r3, [sp, #108]
	str	r3, [fp, #3660]
	ldr	r3, [sp, #120]
	strb	r3, [fp, #3664]
	ldr	r3, [sp, #124]
	strb	r3, [fp, #3772]
	ldr	r3, [sp, #128]
	strh	r3, [ip, #13]	@ unaligned
.LVL9367:
	b	.L9180
.LVL9368:
.L9544:
.LBE20030:
.LBE20029:
.LBB20084:
	mov	r2, #1
	ldr	r0, .L9577+36
	strb	r2, [r3, #-1189]
	bl	logWarn
.LVL9369:
	b	.L9252
.L9543:
.LBE20084:
.LBB20085:
.LBB20086:
	vldr.32	s13, .L9577+132
	vldr.32	s12, .L9577+136
	vmov.f32	s11, s13
	vmov.f32	s10, s12
	ldr	r3, [sp, #104]
	ldr	r2, [fp, #3600]
	add	r3, r3, r3, lsl #1
	add	r1, r5, r5, lsl #1
	add	r3, r2, r3, lsl #3
	add	r2, r2, r1, lsl #3
.L9214:
.LVL9370:
.LBB20087:
.LBB20088:
	vldr.32	s14, [r3]
.LVL9371:
	vcmpe.f32	s14, s10
	vldr.32	s15, [r3, #4]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s14
	vmovle.f32	s10, s14
.LVL9372:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s12
	vmovle.f32	s11, s14
.LVL9373:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s15
	vmovle.f32	s12, s15
.LVL9374:
	vmrs	APSR_nzcv, FPSCR
.LBE20088:
	add	r3, r3, #24
.LVL9375:
	vmovle.f32	s13, s15
.LVL9376:
	cmp	r2, r3
	bne	.L9214
.LVL9377:
.LBE20087:
.LBB20089:
	ldr	r3, [fp, #3660]
.LVL9378:
	cmp	r3, #0
	beq	.L9215
.LVL9379:
	ldr	r2, [fp, #3648]
	cmp	r3, #1
	str	r2, [sp, #136]
.LVL9380:
	beq	.L9364
.LVL9381:
	ldr	r2, [fp, #3652]
	cmp	r3, #2
	str	r2, [sp, #140]
.LVL9382:
	beq	.L9365
.LVL9383:
	ldr	r3, [fp, #3656]
	mov	r1, #2
	str	r3, [sp, #144]
.LVL9384:
	mov	r3, #3
.LVL9385:
.L9216:
.LBE20089:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	streq	r3, [sp, #76]
	beq	.L9219
	add	r1, r1, #2
	str	r1, [sp, #76]
.L9217:
.LVL9386:
	add	r3, sp, r3, lsl #2
.LVL9387:
	str	r2, [r3, #136]
.LBB20090:
.LVL9388:
.L9219:
.LBB20091:
	vcvt.f64.f32	d7, s10
	vmov.f64	d10, d7
	vcvt.f64.f32	d7, s11
	vmov.f64	d9, d7
	vcvt.f64.f32	d7, s12
	vmov.f64	d11, d7
	vcvt.f64.f32	d7, s13
.LBE20091:
	mov	r7, #0
.LBB20137:
	vmov.f64	d8, d7
.LBB20092:
.LBB20093:
	add	r3, r10, #15808
	add	r3, r3, #56
	str	r3, [sp, #80]
	add	r3, sp, #136
	str	r3, [sp, #72]
	add	r3, sp, #152
	add	r6, sp, #272
	add	r9, r10, #16384
	str	r3, [sp, #68]
	str	fp, [sp, #88]
.LVL9389:
.L9248:
.LBE20093:
.LBE20092:
	ldr	r3, [sp, #72]
	ldr	r4, [r3], #4
	str	r3, [sp, #72]
.LVL9390:
.LBB20130:
.LBI20092:
.LBB20123:
	ldr	r3, [sp, #80]
	cmp	r4, r3
	beq	.L9220
.LVL9391:
.LBB20094:
	ldr	ip, [r10, #740]
	cmp	ip, #0
	movne	r2, #0
	ldrne	r3, [r10, #736]
	beq	.L9222
.LVL9392:
.L9232:
.LBB20095:
	ldrb	r1, [r3]	@ zero_extendqisi2
	cmp	r1, #0
	beq	.L9224
	ldr	r5, [r3, #28]
	cmp	r5, #0
	beq	.L9224
.LVL9393:
.LBB20096:
	ldr	lr, [r3, #20]
	ldr	r1, [r3, #24]
	mul	lr, r1, lr
	cmp	lr, #0
	movgt	r0, #0
	ble	.L9224
.LVL9394:
.L9228:
.LBB20097:
.LBE20097:
.LBB20098:
	cmp	r4, r5
	ldr	r1, [r5, #52]
	beq	.L9226
	cmp	r4, r1
	beq	.L9368
.LBE20098:
	add	r0, r0, #1
.LVL9395:
	cmp	r0, lr
	add	r5, r5, #60
.LVL9396:
	bne	.L9228
.LVL9397:
.L9224:
.LBE20096:
.LBE20095:
	add	r2, r2, #1
.LVL9398:
	cmp	r2, ip
	add	r3, r3, #100
.LVL9399:
	bne	.L9232
.LVL9400:
.L9222:
.LBE20094:
.LBB20105:
	ldr	r3, [sp, #100]
	ldr	r3, [r3, #464]
	cmp	r3, #0
	beq	.L9233
	mov	r2, #0
	ldr	r1, [r3, #-16]
	sub	r3, r3, #4
.LBB20106:
.LBB20107:
.LVL9401:
.LBE20107:
.LBE20106:
	cmp	r1, r2
	ble	.L9233
.L9240:
.LBB20113:
	ldr	r5, [r3, #4]!
.LVL9402:
.LBB20108:
	add	ip, r5, #28
	cmp	r4, ip
	add	r0, r5, #52
	beq	.L9371
.LVL9403:
.LBE20108:
.LBE20113:
.LBB20114:
.LBB20109:
	cmp	r4, r0
	beq	.L9559
.LBE20109:
.LBE20114:
	add	r2, r2, #1
.LVL9404:
.LBB20115:
.LBB20110:
.LBE20110:
.LBE20115:
	cmp	r1, r2
	bgt	.L9240
.LVL9405:
.L9233:
.LBE20105:
.LBB20118:
	ldr	r1, [r9, #3424]
	cmp	r1, #0
	beq	.L9244
	ldr	r2, [r9, #3420]
	mov	r3, #0
	add	r2, r2, #12
	b	.L9243
.LVL9406:
.L9241:
	add	r3, r3, #1
.LVL9407:
	cmp	r3, r1
	add	r2, r2, #264
	beq	.L9244
.LVL9408:
.L9243:
	cmp	r4, r2
	bne	.L9241
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L9577+40
	bl	snprintf
.LVL9409:
.L9242:
.LBE20118:
.LBE20123:
.LBE20130:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL9410:
	mov	r2, #40
	mov	r5, r0
.LVL9411:
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL9412:
	bl	memset
.LVL9413:
	b	.L9223
.LVL9414:
.L9538:
.LBE20137:
.LBE20090:
.LBE20086:
.LBE20085:
.LBB20153:
.LBB20083:
.LBB20066:
.LBB20059:
.LBB20056:
	add	r6, r6, #1
.LVL9415:
	cmp	r2, r6
	bhi	.L9201
.L9556:
.LBE20056:
.LBE20059:
	ldr	r3, [sp, #84]
	ldr	r2, [sp, #96]
	add	r3, r3, #1
	cmp	r3, r2
	str	r3, [sp, #84]
.LVL9416:
	beq	.L9202
	add	r7, r7, #24
	mov	r8, r7
.LBB20060:
.LBB20057:
	mov	r6, #0
.LVL9417:
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	b	.L9184
.LVL9418:
.L9558:
.LBB20053:
.LBB20048:
	ldr	ip, [sp, #64]
	cmp	r1, #0
	mul	lr, ip, lr
	ldr	r0, [sp, #68]
	ldr	r5, [sp, #72]
.LVL9419:
	beq	.L9194
.LVL9420:
.LBB20041:
.LBB20042:
	cmp	lr, #0
	movne	r4, #0
.LVL9421:
	subne	r5, r5, #2
	strne	r8, [sp, #64]
	beq	.L9196
.LVL9422:
.L9200:
	ldrh	ip, [r5, #2]!
	add	r4, r4, #1
.LVL9423:
	add	ip, ip, #1
	tst	ip, #14
	moveq	ip, #1
	movne	ip, #0
.LVL9424:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L9200
.LVL9425:
.L9537:
	ldr	r8, [sp, #64]
.LVL9426:
.L9198:
.LBE20042:
.LBE20041:
	ldr	r5, [sp, #92]
	ldr	lr, [r5, #3204]
.LVL9427:
	add	r4, lr, #1
	and	lr, lr, #15
.LVL9428:
	add	lr, lr, lr, lsl #2
.LVL9429:
	add	lr, r10, lr, lsl #2
	str	r4, [r5, #3204]
.LVL9430:
	add	lr, lr, #19200
	ldrh	r4, [r0, #10]
.LVL9431:
	ldrh	r0, [r0, #8]
	strd	r2, [lr, #68]
.LVL9432:
	str	r1, [lr, #76]
	strh	r4, [lr, #80]	@ movhi
	strh	r0, [lr, #82]	@ movhi
	strb	ip, [lr, #84]
.LVL9433:
.L9192:
.LBE20048:
.LBE20053:
	cmp	ip, #0
	beq	.L9534
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	add	r6, r6, #1
.LVL9434:
	b	.L9184
.LVL9435:
.L9194:
.LBB20054:
.LBB20049:
.LBB20043:
.LBB20044:
	cmp	lr, #0
	movne	r4, r1
.LVL9436:
	subne	r5, r5, #4
	strne	r8, [sp, #64]
	beq	.L9196
.LVL9437:
.L9199:
	ldr	ip, [r5, #4]!
	add	r4, r4, #1
.LVL9438:
	add	ip, ip, #1
	tst	ip, #254
	moveq	ip, #1
	movne	ip, #0
.LVL9439:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L9199
	b	.L9537
.LVL9440:
.L9196:
.LBE20044:
.LBE20043:
	mov	ip, #1
	b	.L9198
.LVL9441:
.L9202:
.LBE20049:
.LBE20054:
.LBE20057:
.LBE20060:
.LBE20066:
.LBB20067:
	ldr	r2, .L9577+44
	mov	r5, r9
	ldrb	r3, [r2, #-1191]	@ zero_extendqisi2
.LVL9442:
	ldr	r4, [sp, #76]
	cmp	r3, #0
	ldr	r7, [sp, #80]
.LBE20067:
.LVL9443:
.LBB20068:
	bne	.L9207
	b	.L9560
.LVL9444:
.L9561:
.LBE20068:
.LBB20069:
.LBB20070:
	bl	C3D_GetTexEnv
.LVL9445:
	mov	r3, #4
	mov	r2, #2
	mov	r6, r3
.LVL9446:
.L9205:
.LBB20071:
.LBI20071:
.LBB20072:
	strh	r2, [r0, #16]	@ movhi
.LVL9447:
.LBE20072:
.LBE20071:
	mov	r1, #0
	mov	r0, r10
	ldr	r2, [fp, #3840]
	strb	r3, [fp, #3833]
	bl	addHoldDraw
.LVL9448:
.LBE20070:
	subs	r4, r4, r6
.LVL9449:
	beq	.L9203
.LVL9450:
.L9207:
.LBB20077:
	cmp	r4, #3
	mov	r0, #0
	bhi	.L9561
.LVL9451:
	cmp	r4, #1
	beq	.L9562
	bl	C3D_GetTexEnv
.LVL9452:
	mov	r3, #2
	mov	r2, #1
	mov	r6, r3
	b	.L9205
.L9562:
.LVL9453:
	bl	C3D_GetTexEnv
.LVL9454:
.LBB20075:
.LBB20073:
	mov	r1, #0
.LBE20073:
.LBE20075:
	ldr	r2, [fp, #3840]
.LBB20076:
.LBB20074:
	strh	r1, [r0, #16]	@ movhi
.LVL9455:
.LBE20074:
.LBE20076:
	mov	r0, r10
	strb	r4, [fp, #3833]
	bl	addHoldDraw
.LVL9456:
.LBE20077:
.L9203:
.LBE20069:
	mov	r0, #0
	bl	C3D_GetTexEnv
.LVL9457:
.LBB20078:
.LBI20078:
.LBB20079:
	mov	r3, #0
	strh	r3, [r0, #16]	@ movhi
.LVL9458:
.LBE20079:
.LBE20078:
	mov	r3, #1
	strb	r3, [fp, #3833]
	ldr	r3, [fp, #3840]
	str	r3, [sp, #96]
	b	.L9208
.LVL9459:
.L9560:
.LBB20080:
	mov	r3, #1
	mov	r1, r4
	ldr	r0, .L9577+48
	strb	r3, [r2, #-1191]
	bl	logWarn
.LVL9460:
.LBE20080:
.LBB20081:
	ldr	r4, [fp, #3836]
.LBE20081:
.LBB20082:
.LVL9461:
	cmp	r4, #0
	bne	.L9207
	b	.L9203
.LVL9462:
.L9547:
.LBE20082:
.LBE20083:
.LBE20153:
.LBB20154:
.LBI19470:
.LBB19742:
	add	r8, sp, #272
.LBB19472:
	mov	r4, r0
.LBE19472:
	mov	r5, r8
.LBB19485:
.LBB19473:
.LBB19474:
	mov	r6, r0
.LBE19474:
.LBE19473:
.LBE19485:
	ldr	r2, [fp, #3644]
	add	r7, sp, #152
.LBB19486:
.LBB19487:
	ldr	r3, [r2, #12]
.LBE19487:
.LBE19486:
	str	r2, [sp, #72]
.LVL9463:
.LBB19489:
.LBI19486:
.LBB19488:
	bic	r3, r3, #6
	str	r3, [r2, #12]
.LVL9464:
.LBE19488:
.LBE19489:
	ldr	r3, [sp, #100]
.LBB19490:
.LBB19480:
.LBB19475:
	str	r7, [sp, #76]
.LBE19475:
.LBE19480:
.LBE19490:
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	str	r3, [sp, #68]
.LVL9465:
.LBB19491:
.L9262:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9466:
	mov	lr, r7
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r5, r5, #20
	str	r3, [lr]
.LBB19481:
.LBI19473:
.LBB19476:
	ldr	r3, .L9577+108
.LBE19476:
.LBE19481:
	add	r4, r4, #1
.LVL9467:
.LBB19482:
.LBB19477:
	str	r3, [r5, #-20]
	mvn	r3, #0
.LBE19477:
.LBE19482:
	cmp	r4, #6
.LBB19483:
.LBB19478:
	stmdb	r5, {r3, r6}
.LBE19478:
.LBE19483:
	add	r7, r7, #20
.LBB19484:
.LBB19479:
	str	r6, [r5, #-16]
	str	r6, [r5, #-12]
.LBE19479:
.LBE19484:
.LVL9468:
	bne	.L9262
.LBE19491:
	ldr	r3, [sp, #68]
	ldr	r7, [sp, #76]
	cmp	r3, #2
	beq	.L9563
.LVL9469:
.LBB19492:
.LBI19492:
.LBB19493:
.LBI19493:
.LBB19494:
.LBE19494:
.LBE19493:
.LBB19498:
.LBI19498:
.LBB19499:
.LBE19499:
.LBE19498:
.LBB19501:
.LBI19501:
.LBB19502:
.LBE19502:
.LBE19501:
.LBB19505:
.LBI19505:
.LBB19506:
.LBE19506:
.LBE19505:
.LBE19492:
.LBB19517:
.LBI19517:
.LBB19518:
.LBI19518:
.LBB19519:
.LBE19519:
.LBE19518:
.LBB19523:
.LBI19523:
.LBB19524:
.LBE19524:
.LBE19523:
.LBB19526:
.LBI19526:
.LBB19527:
.LBE19527:
.LBE19526:
.LBB19529:
.LBI19529:
.LBB19530:
.LBE19530:
.LBE19529:
.LBE19517:
.LBB19540:
.LBI19540:
.LBB19541:
.LBI19541:
.LBB19542:
.LBE19542:
.LBE19541:
.LBB19545:
.LBI19545:
.LBB19546:
.LBE19546:
.LBE19545:
.LBB19548:
.LBI19548:
.LBB19549:
.LBE19549:
.LBE19548:
.LBB19551:
.LBI19551:
.LBB19552:
.LBE19552:
.LBE19551:
.LBE19540:
.LBB19559:
.LBI19559:
.LBB19560:
.LBI19560:
.LBB19561:
.LBE19561:
.LBE19560:
.LBB19564:
.LBI19564:
.LBB19565:
.LBE19565:
.LBE19564:
.LBB19567:
.LBI19567:
.LBB19568:
.LBE19568:
.LBE19567:
.LBB19570:
.LBI19570:
.LBB19571:
.LBE19571:
.LBE19570:
.LBE19559:
.LBB19578:
.LBI19578:
.LBB19579:
.LBE19579:
.LBE19578:
.LBB19583:
.LBB19533:
.LBB19520:
	mvn	r3, #0
.LBE19520:
.LBE19533:
.LBE19583:
.LBB19584:
.LBB19509:
.LBB19495:
	mov	r1, #16
.LBE19495:
.LBE19509:
.LBE19584:
.LBB19585:
.LBB19580:
	mov	r0, #223
.LBE19580:
.LBE19585:
.LBB19586:
.LBB19534:
.LBB19521:
	str	r3, [sp, #304]
.LBE19521:
.LBE19534:
.LBE19586:
.LBB19587:
.LBB19573:
.LBB19562:
	str	r3, [sp, #344]
.LBE19562:
.LBE19573:
.LBE19587:
.LBB19588:
.LBB19510:
.LBB19503:
	mov	r2, #4
.LBE19503:
.LBE19510:
.LBE19588:
.LBB19589:
.LBB19535:
.LBB19531:
	mov	r3, #2
.LBE19531:
.LBE19535:
.LBE19589:
.LBB19590:
.LBB19581:
	add	ip, sp, #352
.LVL9470:
.LBE19581:
.LBE19590:
.LBB19591:
.LBB19511:
.LBB19496:
	str	r6, [sp, #288]
.LBE19496:
.LBE19511:
.LBE19591:
.LBB19592:
.LBB19536:
.LBB19522:
	str	r6, [sp, #296]
.LBE19522:
.LBE19536:
.LBB19537:
.LBB19528:
	str	r4, [sp, #300]
.LBE19528:
.LBE19537:
.LBE19592:
.LBB19593:
.LBB19574:
.LBB19569:
	str	r4, [sp, #340]
.LBE19569:
.LBE19574:
.LBE19593:
.LBB19594:
.LBB19554:
.LBB19543:
	str	r6, [sp, #328]
.LBE19543:
.LBE19554:
.LBE19594:
.LBB19595:
.LBB19575:
.LBB19563:
	str	r6, [sp, #336]
.LBE19563:
.LBE19575:
.LBE19595:
.LBB19596:
.LBB19582:
	strh	r0, [ip]	@ movhi
.LVL9471:
.LBE19582:
.LBE19596:
.LBB19597:
.LBI19597:
.LBB19598:
.LBE19598:
.LBE19597:
.LBB19600:
.LBB19512:
.LBB19497:
	str	r1, [sp, #276]
.LBE19497:
.LBE19512:
.LBE19600:
.LBB19601:
.LBB19555:
.LBB19544:
	str	r1, [sp, #316]
.LBE19544:
.LBE19555:
.LBE19601:
.LBB19602:
.LBB19603:
	add	r1, sp, #380
.LBE19603:
.LBE19602:
.LBB19606:
.LBB19513:
.LBB19504:
	str	r2, [sp, #280]
.LBE19504:
.LBE19513:
.LBE19606:
.LBB19607:
.LBB19538:
.LBB19532:
	str	r3, [sp, #308]
.LBE19532:
.LBE19538:
.LBE19607:
.LBB19608:
.LBB19556:
.LBB19550:
	str	r2, [sp, #320]
.LBE19550:
.LBE19556:
.LBE19608:
.LBB19609:
.LBB19604:
	strh	r2, [r1]	@ movhi
.LBE19604:
.LBE19609:
.LBB19610:
.LBB19611:
	add	r2, sp, #368
.LBE19611:
.LBE19610:
.LBB19614:
.LBB19576:
.LBB19572:
	str	r3, [sp, #348]
.LBE19572:
.LBE19576:
.LBE19614:
.LBB19615:
.LBB19612:
	strh	r3, [r2]	@ movhi
.LBE19612:
.LBE19615:
.LBB19616:
.LBB19599:
	mov	r3, #1
	add	r2, sp, #360
	strh	r3, [r2]	@ movhi
.LVL9472:
.LBE19599:
.LBE19616:
.LBB19617:
.LBI19610:
.LBB19613:
.LBE19613:
.LBE19617:
.LBB19618:
.LBI19618:
.LBB19619:
.LBE19619:
.LBE19618:
.LBB19622:
.LBB19514:
.LBB19507:
	ldr	r3, .L9577+72
.LBE19507:
.LBE19514:
.LBE19622:
.LBB19623:
.LBB19620:
	add	r2, sp, #372
.LVL9473:
.LBE19620:
.LBE19623:
.LBB19624:
.LBB19515:
.LBB19508:
	str	r3, [sp, #284]
.LBE19508:
.LBE19515:
.LBE19624:
.LBB19625:
.LBB19557:
.LBB19553:
	str	r3, [sp, #324]
.LBE19553:
.LBE19557:
.LBE19625:
.LBB19626:
.LBB19539:
.LBB19525:
	ldr	r3, .L9577+68
	str	r3, [sp, #292]
.LBE19525:
.LBE19539:
.LBE19626:
.LBB19627:
.LBB19577:
.LBB19566:
	str	r3, [sp, #332]
.LBE19566:
.LBE19577:
.LBE19627:
.LBB19628:
.LBB19516:
.LBB19500:
	ldr	r3, .L9577+52
	str	r3, [sp, #272]
.LBE19500:
.LBE19516:
.LBE19628:
.LBB19629:
.LBB19558:
.LBB19547:
	add	r3, r3, #32
	str	r3, [sp, #312]
.LBE19547:
.LBE19558:
.LBE19629:
.LBB19630:
.LBB19621:
	ldr	r3, .L9577+56
	strh	r3, [r2]	@ movhi
.LVL9474:
.LBE19621:
.LBE19630:
.LBB19631:
.LBI19602:
.LBB19605:
.L9264:
.LBE19605:
.LBE19631:
	ldr	r5, [sp, #100]
.LBB19632:
.LBB19633:
.LBB19634:
.LBB19635:
	mov	r4, #1
.LBE19635:
.LBE19634:
.LBE19633:
.LBE19632:
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL9475:
	mov	r3, r5
	vldr.32	s13, [r5, #656]
	vldr.32	s14, [r5, #660]
	vldr.32	s15, [r5, #664]
	vldr.32	s11, [r5, #668]
.LVL9476:
	vldr.32	s12, [r5, #672]
	ldr	lr, [r3, #684]	@ float
	add	r3, r3, #540
	ldrsb	r2, [r3]
.LVL9477:
.LBB19647:
.LBI19632:
.LBB19642:
.LBB19639:
.LBI19634:
.LBB19636:
.LBE19636:
.LBE19639:
	ldr	r1, .L9577+128
.LBE19642:
.LBE19647:
	ldrsb	r3, [r3, #1]
.LBB19648:
.LBB19643:
.LBB19640:
.LBB19637:
	ldr	ip, .L9577+124
.LBE19637:
.LBE19640:
.LBE19643:
.LBE19648:
	ldr	r6, [r5, #676]	@ float
	ldr	r5, [r5, #680]	@ float
.LBB19649:
.LBB19644:
.LBB19641:
.LBB19638:
	strb	r4, [ip, r2]
.LVL9478:
.LBE19638:
.LBE19641:
.LBE19644:
.LBE19649:
	mov	r0, #0
.LBB19650:
.LBB19645:
	add	r2, r1, r2, lsl #4
.LVL9479:
.LBE19645:
.LBE19650:
.LBB19651:
.LBB19652:
.LBB19653:
.LBB19654:
	strb	r4, [ip, r3]
.LBE19654:
.LBE19653:
	add	r3, r1, r3, lsl #4
.LBE19652:
.LBE19651:
	ldr	r1, [sp, #72]
.LBB19658:
.LBB19646:
	vstr.32	s13, [r2, #12]
	vstr.32	s14, [r2, #8]
	vstr.32	s15, [r2, #4]
	vstr.32	s11, [r2]
.LVL9480:
.LBE19646:
.LBE19658:
.LBB19659:
.LBI19651:
.LBB19657:
.LBB19656:
.LBI19653:
.LBB19655:
.LBE19655:
.LBE19656:
	vstr.32	s12, [r3, #12]
	str	r6, [r3, #8]	@ float
	str	r5, [r3, #4]	@ float
	str	lr, [r3]	@ float
.LVL9481:
.LBE19657:
.LBE19659:
	bl	C3D_TexBind
.LVL9482:
	ldr	r3, [sp, #68]
	mov	r0, r4
	cmp	r3, #2
	beq	.L9564
	ldr	r4, [sp, #72]
	mov	r1, r4
	bl	C3D_TexBind
.LVL9483:
	mov	r1, r4
	mov	r0, #2
	bl	C3D_TexBind
.LVL9484:
.L9266:
.LBB19660:
	mov	r4, #0
.LVL9485:
.L9267:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9486:
	mov	lr, r8
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9487:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r8, r8, #20
	str	r3, [ip]
.LVL9488:
	bne	.L9267
.LBE19660:
	ldr	r3, [sp, #68]
	cmp	r3, #2
	beq	.L9268
	mov	r1, #2
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL9489:
	mov	r0, r10
	ldr	r1, [fp, #3608]
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL9490:
	add	r3, r10, #20480
	mov	r0, #3
	ldrb	r1, [r3, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL9491:
.L9269:
.LBB19661:
	mov	r4, #0
.LVL9492:
.L9270:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9493:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9494:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL9495:
	bne	.L9270
.LVL9496:
.L9539:
.LBE19661:
.LBE19742:
.LBE20154:
.LBB20155:
.LBB19917:
.LBB19747:
	mov	r4, #0
	ldr	r3, .L9577+60
.LBE19747:
	ldr	r0, [fp, #3768]
.LBB19748:
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL9497:
	str	r4, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL9498:
.LBE19748:
	bl	C3D_BindProgram
.LVL9499:
	strb	r4, [r9, #3209]
.LVL9500:
	b	.L9260
.L9549:
.LBE19917:
.LBE20155:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	mov	r0, r10
	cmp	r3, #26
	ldr	r1, [sp, #64]
	beq	.L9565
.LVL9501:
	cmp	r3, #27
	beq	.L9566
	bl	drawProphecyBatch
.LVL9502:
	b	.L9260
.LVL9503:
.L9563:
.LBB20156:
.LBB19743:
.LBB19662:
.LBI19662:
.LBB19663:
.LBI19663:
.LBB19664:
.LBE19664:
.LBE19663:
.LBB19667:
.LBI19667:
.LBB19668:
.LBE19668:
.LBE19667:
.LBB19671:
.LBI19671:
.LBB19672:
.LBE19672:
.LBE19671:
.LBB19674:
.LBI19674:
.LBB19675:
.LBE19675:
.LBE19674:
.LBE19662:
.LBB19685:
.LBI19685:
.LBB19686:
.LBI19686:
.LBB19687:
.LBE19687:
.LBE19686:
.LBB19690:
.LBI19690:
.LBB19691:
.LBE19691:
.LBE19690:
.LBB19694:
.LBI19694:
.LBB19695:
.LBE19695:
.LBE19694:
.LBB19697:
.LBI19697:
.LBB19698:
.LBE19698:
.LBE19697:
.LBB19701:
.LBB19688:
	mvn	r3, #0
	str	r3, [sp, #304]
.LBE19688:
.LBE19701:
.LBB19702:
.LBB19699:
	ldr	r3, [sp, #68]
.LBE19699:
.LBE19702:
.LBE19685:
.LBB19708:
.LBB19709:
	add	r2, sp, #328
.LBE19709:
.LBE19708:
.LBB19712:
.LBB19703:
.LBB19696:
	str	r4, [sp, #300]
.LBE19696:
.LBE19703:
.LBB19704:
.LBB19700:
	str	r3, [sp, #308]
.LVL9504:
.LBE19700:
.LBE19704:
.LBE19712:
.LBB19713:
.LBI19708:
.LBB19710:
.LBE19710:
.LBE19713:
.LBB19714:
.LBB19678:
.LBB19665:
	str	r6, [sp, #288]
.LBE19665:
.LBE19678:
.LBE19714:
.LBB19715:
.LBB19705:
.LBB19689:
	str	r6, [sp, #296]
.LBE19689:
.LBE19705:
.LBE19715:
.LBB19716:
.LBB19711:
	strh	r3, [r2]	@ movhi
.LVL9505:
.LBE19711:
.LBE19716:
.LBB19717:
.LBI19717:
.LBB19718:
.LBE19718:
.LBE19717:
.LBB19720:
.LBB19679:
.LBB19673:
	mov	r3, #4
	str	r3, [sp, #280]
.LBE19673:
.LBE19679:
.LBB19680:
.LBB19666:
	mov	r3, #16
	str	r3, [sp, #276]
.LBE19666:
.LBE19680:
.LBE19720:
.LBB19721:
.LBB19719:
	mov	r3, #3
	add	r2, sp, #332
.LVL9506:
	strh	r3, [r2]	@ movhi
.LVL9507:
.LBE19719:
.LBE19721:
.LBB19722:
.LBI19722:
.LBB19723:
.LBE19723:
.LBE19722:
.LBB19726:
.LBB19727:
	mov	r3, #1
	add	r2, sp, #348
.LVL9508:
	strh	r3, [r2, #2]	@ movhi
.LBE19727:
.LBE19726:
.LBB19730:
.LBB19724:
	ldr	r3, [sp, #336]
.LBE19724:
.LBE19730:
	ldr	r4, [sp, #100]
.LVL9509:
.LBB19731:
.LBB19725:
	bic	r3, r3, #16711680
	bic	r3, r3, #53248
	orr	r3, r3, #8192
	str	r3, [sp, #336]
.LVL9510:
.LBE19725:
.LBE19731:
.LBB19732:
.LBI19726:
.LBB19728:
.LBE19728:
.LBE19732:
.LBB19733:
.LBB19681:
.LBB19669:
	ldr	r3, .L9577+64
.LBE19669:
.LBE19681:
.LBE19733:
	ldr	ip, [sp, #72]
.LBB19734:
.LBB19682:
.LBB19670:
	str	r3, [sp, #272]
.LBE19670:
.LBE19682:
.LBE19734:
.LBB19735:
.LBB19706:
.LBB19692:
	ldr	r3, .L9577+68
.LBE19692:
.LBE19706:
.LBE19735:
	add	lr, r4, #632
.LBB19736:
.LBB19707:
.LBB19693:
	str	r3, [sp, #292]
.LBE19693:
.LBE19707:
.LBE19736:
.LBB19737:
.LBB19683:
.LBB19676:
	ldr	r3, .L9577+72
.LBE19676:
.LBE19683:
.LBE19737:
.LBB19738:
.LBB19729:
	add	r2, r2, #2
.LBE19729:
.LBE19738:
.LBB19739:
.LBB19684:
.LBB19677:
	str	r3, [sp, #284]
.LBE19677:
.LBE19684:
.LBE19739:
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
.LVL9511:
	ldm	ip, {r0, r1}
	stm	lr, {r0, r1}
.LVL9512:
.LBB19740:
.LBI19740:
.LBB19741:
	ldr	r3, [r4, #644]
	orr	r3, r3, #6
	str	r3, [r4, #644]
.LVL9513:
	b	.L9264
.LVL9514:
.L9368:
.LBE19741:
.LBE19740:
.LBE19743:
.LBE20156:
.LBB20157:
.LBB20148:
.LBB20143:
.LBB20138:
.LBB20131:
.LBB20124:
.LBB20119:
.LBB20103:
.LBB20101:
.LBB20099:
	ldr	r3, .L9577+88
.LVL9515:
.L9227:
	ldrb	ip, [r5, #41]	@ zero_extendqisi2
	ldr	lr, .L9577+140
	cmp	ip, #0
	ldr	r1, .L9577+76
	movne	r1, lr
	ldr	ip, [r5, #24]
	str	r0, [sp, #4]
	str	r2, [sp]
	str	r1, [sp, #8]
	mov	r0, r6
.LVL9516:
	mov	r1, #160
	ldr	r2, .L9577+80
.LVL9517:
	str	ip, [sp, #12]
	bl	snprintf
.LVL9518:
	ldr	fp, [r5, #56]
.LVL9519:
.L9230:
.LBE20099:
.LBE20101:
.LBE20103:
.LBE20119:
.LBE20124:
.LBE20131:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL9520:
	mov	r5, r0
.LVL9521:
	mov	r2, #40
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL9522:
	bl	memset
.LVL9523:
	cmp	fp, #0
	cmpne	r5, fp
	bne	.L9567
.LVL9524:
.L9223:
	ldr	r3, [sp, #68]
	str	r5, [sp, #56]
	str	r3, [sp, #60]
	ldrh	r3, [r4, #8]
	ldr	r0, .L9577+84
	str	r3, [sp, #52]
	ldrh	r3, [r4, #10]
	str	r3, [sp, #48]
	ldrb	r3, [r4, #4]	@ zero_extendqisi2
	and	r3, r3, #15
	str	r3, [sp, #44]
	ldr	r3, [r4]
	vstr.64	d8, [sp, #24]
	vstr.64	d11, [sp, #16]
	vstr.64	d9, [sp, #8]
	vstr.64	d10, [sp]
	str	r3, [sp, #40]
	str	r7, [sp, #32]
	str	r6, [sp, #36]
	ldr	r3, [sp, #64]
	ldr	r2, [r9, #3512]
	ldr	r1, [r8, #348]
	bl	logInfo
.LVL9525:
.LBE20138:
	ldr	r3, [sp, #76]
	add	r7, r7, #1
.LVL9526:
	cmp	r7, r3
	bne	.L9248
	ldr	fp, [sp, #88]
	b	.L9213
.LVL9527:
.L9226:
.LBB20139:
.LBB20132:
.LBB20125:
.LBB20120:
.LBB20104:
.LBB20102:
.LBB20100:
	ldr	ip, .L9577+88
	cmp	r4, r1
	ldr	r3, .L9577+92
.LVL9528:
	moveq	r3, ip
	b	.L9227
.LVL9529:
.L9220:
.LBE20100:
.LBE20102:
.LBE20104:
.LBE20120:
	ldr	r3, .L9577+96
.LBE20125:
.LBE20132:
	mov	r2, #40
.LBB20133:
.LBB20126:
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
.LVL9530:
.LBE20126:
.LBE20133:
	ldr	r0, [sp, #68]
	mov	r1, #0
	bl	memset
.LVL9531:
	mov	r5, #0
	b	.L9223
.LVL9532:
.L9567:
	mov	r3, fp
	mov	r1, #40
	ldr	r2, .L9577+100
	ldr	r0, [sp, #68]
	bl	snprintf
.LVL9533:
	b	.L9223
.LVL9534:
.L9546:
.LBE20139:
.LBE20143:
.LBE20148:
.LBE20157:
.LBB20158:
.LBB19469:
.LBB19461:
	mov	r0, #1
	ldr	r2, [r5]
	strb	r0, [r3, #-1188]
	ldr	r1, [r4]
	ldr	r0, .L9577+104
	bl	logWarn
.LVL9535:
	b	.L9259
.L9545:
.LBE19461:
	mov	r0, #16384
	bl	CtrGpu_canWrapCommandBuffer
.LVL9536:
	cmp	r0, #0
	beq	.L9255
	mov	r0, r10
	bl	flushVertexCache
.LVL9537:
.LBB19462:
.LBI19462:
.LBB19463:
	mov	r3, #0
	str	r3, [r9, #3544]
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9256
	mov	r1, #1
	mov	r0, r10
	bl	reserveGxCommands.part.0.constprop.0
.LVL9538:
.L9256:
.LBE19463:
.LBE19462:
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	bls	.L9250
	mov	r0, #0
	bl	C3D_FrameSplit
.LVL9539:
	bl	CtrGpu_wrapCommandBuffer
.LVL9540:
	mov	r1, #0
	ldr	r2, [sp, #100]
	ldr	r3, [r2, #792]
	add	r3, r3, #1
	str	r3, [r2, #792]
.LBB19464:
	ldr	r3, [r9, #3424]
.LBE19464:
	strb	r1, [r9, #3540]
.LBB19465:
	cmp	r3, r1
.LBE19465:
	strb	r1, [r9, #3552]
.LBB19466:
.LVL9541:
	beq	.L9257
	ldr	r2, [r9, #3420]
	add	r3, r3, r3, lsl #5
	add	r3, r2, r3, lsl #3
.LVL9542:
.L9258:
	strb	r1, [r2, #41]
	add	r2, r2, #264
	cmp	r3, r2
	bne	.L9258
.L9257:
.LBE19466:
.LVL9543:
.LBB19467:
.LBI19467:
.LBB19468:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9250
	mov	r0, r10
	bl	applyAllState
.LVL9544:
	b	.L9250
.LVL9545:
.L9548:
.LBE19468:
.LBE19467:
.LBE19469:
.LBE20158:
.LBB20159:
.LBI19745:
.LBB19918:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL9546:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
	add	r0, r10, #15808
	lsrne	r3, r3, #5
.LVL9547:
.LBB19749:
.LBI19749:
.LBB19750:
.LBE19750:
.LBE19749:
	add	r0, r0, #56
.LBB19755:
.LBB19751:
	cmp	r1, r0
	moveq	r2, #0
	andne	r2, r3, #1
	add	r7, sp, #272
.LBE19751:
.LBE19755:
.LBB19756:
	mov	r5, #0
.LBE19756:
.LBB19769:
.LBB19770:
	mov	r4, r7
.LBE19770:
.LBE19769:
.LBB19772:
.LBB19752:
	ldr	lr, [r1, #12]
	rsb	r2, r2, #0
	bic	lr, lr, #6
	and	r2, r2, #6
.LBE19752:
.LBE19772:
	ldr	ip, [r8, #2324]
.LBB19773:
.LBB19753:
	orr	r2, r2, lr
.LBE19753:
.LBE19773:
	ldr	r0, [r8, #2328]
.LBB19774:
.LBB19754:
	str	r2, [r1, #12]
.LVL9548:
.LBE19754:
.LBE19774:
.LBB19775:
.LBI19775:
.LBB19776:
	ldr	r2, [ip, #12]
	rsb	r3, r3, #0
.LVL9549:
	and	r3, r3, #6
.LVL9550:
	bic	r2, r2, #6
	orr	r2, r2, r3
	str	r2, [ip, #12]
.LVL9551:
.LBE19776:
.LBE19775:
.LBB19777:
.LBI19769:
.LBB19771:
	ldr	r2, [r0, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r0, #12]
.LVL9552:
.LBE19771:
.LBE19777:
.LBB19778:
.LBB19757:
.LBB19758:
	str	r1, [sp, #72]
	str	r6, [sp, #76]
.LVL9553:
.L9274:
.LBE19758:
.LBE19757:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL9554:
	mov	lr, r6
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB19764:
.LBB19759:
	ldr	r2, .L9577+108
.LBE19759:
.LBE19764:
	str	r3, [lr]
.LBB19765:
.LBI19757:
.LBB19760:
	mov	r3, #0
.LBE19760:
.LBE19765:
	add	r4, r4, #20
.LBB19766:
.LBB19761:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE19761:
.LBE19766:
	add	r5, r5, #1
.LVL9555:
	cmp	r5, #6
.LBB19767:
.LBB19762:
	strd	r2, [r4, #-8]
.LBE19762:
.LBE19767:
	add	r6, r6, #20
.LBB19768:
.LBB19763:
	str	r3, [r4, #-12]
.LBE19763:
.LBE19768:
.LVL9556:
	bne	.L9274
.LBE19778:
	ldrb	r2, [r8, #2320]	@ zero_extendqisi2
	ldrb	r3, [r8, #2396]	@ zero_extendqisi2
	cmp	r2, #1
	ldr	r1, [sp, #72]
	ldr	r6, [sp, #76]
	lsl	r3, r3, #24
.LVL9557:
	beq	.L9568
	cmp	r2, #4
	beq	.L9569
.LVL9558:
.LBB19779:
.LBI19779:
.LBB19780:
.LBE19780:
.LBE19779:
.LBB19782:
.LBB19783:
	mov	r2, #95
.LBE19783:
.LBE19782:
.LBB19786:
.LBB19787:
	str	r3, [sp, #344]
.LBE19787:
.LBE19786:
.LBB19789:
.LBB19790:
	mov	r3, #1
.LVL9559:
.LBE19790:
.LBE19789:
.LBB19793:
.LBB19784:
	add	r0, sp, #312
	strh	r2, [r0]	@ movhi
.LBE19784:
.LBE19793:
.LBB19794:
.LBB19791:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE19791:
.LBE19794:
.LBB19795:
.LBB19796:
	add	r2, sp, #340
	strh	r3, [r2]	@ movhi
.LBE19796:
.LBE19795:
.LBB19798:
.LBB19799:
	mov	r3, #239
	add	r2, sp, #332
	strh	r3, [r2]	@ movhi
.LBE19799:
.LBE19798:
.LBB19801:
.LBB19802:
	ldr	r3, [sp, #296]
.LBE19802:
.LBE19801:
.LBB19805:
.LBB19806:
	add	r0, sp, #316
.LBE19806:
.LBE19805:
.LBB19812:
.LBB19803:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #512
	str	r3, [sp, #296]
.LBE19803:
.LBE19812:
.LBB19813:
.LBB19807:
	add	r3, sp, #316
	ldrh	r2, [r3]
.LBE19807:
.LBE19813:
.LBB19814:
.LBB19815:
	add	r3, sp, #336
	ldrh	r3, [r3]
.LBE19815:
.LBE19814:
.LBB19820:
.LBB19808:
	bic	r2, r2, #4032
	bic	r2, r2, #15
.LBE19808:
.LBE19820:
.LBB19821:
.LBB19816:
	bic	r3, r3, #4048
.LBE19816:
.LBE19821:
.LBB19822:
.LBB19809:
	orr	r2, r2, #48
.LBE19809:
.LBE19822:
.LBB19823:
.LBB19817:
	bic	r3, r3, #15
.LBE19817:
.LBE19823:
.LBB19824:
.LBB19810:
	strh	r2, [r0]	@ movhi
.LBE19810:
.LBE19824:
.LBB19825:
.LBB19818:
	orr	r3, r3, #32
	add	r2, sp, #336
	strh	r3, [r2]	@ movhi
.LBE19818:
.LBE19825:
.LBB19826:
.LBB19781:
	ldr	r3, .L9577+112
	str	r3, [sp, #272]
.LVL9560:
.LBE19781:
.LBE19826:
.LBB19827:
.LBI19827:
.LBB19828:
	ldr	r3, .L9577+160
	str	r3, [sp, #280]
.LVL9561:
.LBE19828:
.LBE19827:
.LBB19829:
.LBI19829:
.LBB19830:
.LBE19830:
.LBE19829:
.LBB19832:
.LBI19801:
.LBB19804:
.LBE19804:
.LBE19832:
.LBB19833:
.LBI19833:
.LBB19834:
.LBE19834:
.LBE19833:
.LBB19836:
.LBB19831:
	ldr	r3, .L9577+116
	str	r3, [sp, #292]
.LBE19831:
.LBE19836:
.LBB19837:
.LBB19835:
	ldr	r3, .L9577+120
	str	r3, [sp, #300]
.LVL9562:
.LBE19835:
.LBE19837:
.LBB19838:
.LBI19782:
.LBB19785:
.LBE19785:
.LBE19838:
.LBB19839:
.LBI19805:
.LBB19811:
.LBE19811:
.LBE19839:
.LBB19840:
.LBI19789:
.LBB19792:
.LBE19792:
.LBE19840:
.LBB19841:
.LBI19798:
.LBB19800:
.LBE19800:
.LBE19841:
.LBB19842:
.LBI19814:
.LBB19819:
.LBE19819:
.LBE19842:
.LBB19843:
.LBI19795:
.LBB19797:
.LBE19797:
.LBE19843:
.LBB19844:
.LBI19786:
.LBB19788:
.L9276:
.LBE19788:
.LBE19844:
	ldr	r0, [r8, #2312]
	str	r1, [sp, #68]
	bl	C3D_BindProgram
.LVL9563:
.LBB19845:
.LBB19846:
.LBB19847:
.LBB19848:
.LBB19849:
.LBB19850:
	mov	lr, #1
.LBE19850:
.LBE19849:
.LBE19848:
.LBE19847:
	add	r0, r10, #22784
	ldrsb	r3, [r0, #12]
	ldr	ip, .L9577+124
	ldr	r2, .L9577+128
	ldr	r1, [sp, #68]
	add	ip, r3, ip
	add	r2, r2, r3, lsl #4
	add	r3, r0, #28
	add	r0, r0, #92
.LVL9564:
.L9278:
	vldr.32	s14, [r3]
	vldr.32	s15, [r3, #4]
	ldr	r5, [r3, #8]	@ float
	ldr	r4, [r3, #12]	@ float
.LVL9565:
.LBB19857:
.LBI19847:
.LBB19855:
.LBB19853:
.LBI19849:
.LBB19851:
.LBE19851:
.LBE19853:
.LBE19855:
.LBE19857:
.LBE19846:
	add	r3, r3, #16
.LVL9566:
	cmp	r3, r0
.LBB19859:
.LBB19858:
.LBB19856:
	vstr.32	s14, [r2, #12]
	vstr.32	s15, [r2, #8]
	str	r5, [r2, #4]	@ float
.LBB19854:
.LBB19852:
	strb	lr, [ip], #1
.LVL9567:
.LBE19852:
.LBE19854:
	str	r4, [r2], #16	@ float
.LVL9568:
.LBE19856:
.LBE19858:
.LBE19859:
	bne	.L9278
.LBE19845:
	mov	r0, #0
	bl	C3D_TexBind
.LVL9569:
	mov	r0, #1
	ldr	r1, [r8, #2324]
	bl	C3D_TexBind
.LVL9570:
	mov	r0, #2
	ldr	r1, [r8, #2328]
	bl	C3D_TexBind
.LVL9571:
.LBB19860:
	mov	r4, #0
.LVL9572:
.L9279:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9573:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9574:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL9575:
	bne	.L9279
.LBE19860:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9280
.LVL9576:
.LBB19861:
.LBI19861:
.LBB19862:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9280
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L9570
.LVL9577:
.L9280:
.LBE19862:
.LBE19861:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL9578:
.L9281:
.LBB19863:
	mov	r4, #0
.LVL9579:
.L9282:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9580:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9581:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL9582:
	bne	.L9282
	b	.L9539
.LVL9583:
.L9268:
.LBE19863:
.LBE19918:
.LBE20159:
.LBB20160:
.LBB19744:
	mov	r5, #1
	mov	r2, r4
	mov	r4, #0
.LVL9584:
	mov	r3, #7
	mov	r1, r4
	mov	r0, r4
	strd	r4, [sp]
	bl	C3D_AlphaBlend
.LVL9585:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL9586:
	mov	r2, r5
	mov	r3, r4
	mov	r1, r4
	mov	r0, r4
	str	r4, [sp, #4]
	str	r5, [sp]
	bl	C3D_AlphaBlend
.LVL9587:
	b	.L9269
.LVL9588:
.L9564:
	add	r1, r10, #29184
	add	r1, r1, #120
	bl	C3D_TexBind
.LVL9589:
	b	.L9266
.LVL9590:
.L9371:
.LBE19744:
.LBE20160:
.LBB20161:
.LBB20149:
.LBB20144:
.LBB20140:
.LBB20134:
.LBB20127:
.LBB20121:
.LBB20116:
.LBB20111:
	mov	r0, #120
	mov	fp, #0
.LVL9591:
.L9235:
	ldrb	r2, [r5, #22]	@ zero_extendqisi2
.LVL9592:
	add	r3, r5, fp
	ldrb	ip, [r3, #76]	@ zero_extendqisi2
	ldrb	lr, [r5, #20]	@ zero_extendqisi2
	ldr	r3, .L9577+140
	cmp	r2, #0
	ldr	r1, .L9577+144
	moveq	r1, r3
	cmp	lr, #0
	ldr	r2, .L9577+148
	moveq	r2, r3
	cmp	ip, #0
	ldr	lr, .L9577+152
	movne	lr, r3
	ldmib	r5, {r3, ip}
	str	lr, [sp, #84]
	ldr	lr, [r5, #84]
	str	lr, [sp, #36]
	ldrsh	lr, [r5, #14]
	str	lr, [sp, #32]
	ldrsh	lr, [r5, #12]
	str	lr, [sp, #28]
	ldrsh	lr, [r5, #18]
	str	lr, [sp, #24]
	ldrsh	lr, [r5, #16]
	str	r0, [sp, #4]
	str	lr, [sp, #20]
	ldr	lr, [sp, #84]
	str	r1, [sp, #8]
	str	r2, [sp, #12]
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L9577+156
	str	ip, [sp]
	str	lr, [sp, #16]
	add	r5, r5, fp, lsl #2
.LVL9593:
	bl	snprintf
.LVL9594:
	ldr	fp, [r5, #92]
.LVL9595:
	b	.L9230
.LVL9596:
.L9568:
.LBE20111:
.LBE20116:
.LBE20121:
.LBE20127:
.LBE20134:
.LBE20140:
.LBE20144:
.LBE20149:
.LBE20161:
.LBB20162:
.LBB19919:
.LBB19864:
.LBI19864:
.LBB19865:
.LBE19865:
.LBE19864:
.LBB19867:
.LBI19867:
.LBB19868:
.LBE19868:
.LBE19867:
.LBB19871:
.LBI19871:
.LBB19872:
.LBE19872:
.LBE19871:
.LBB19874:
.LBB19875:
	str	r3, [sp, #304]
.LBE19875:
.LBE19874:
.LBB19877:
.LBB19869:
	ldr	r3, [sp, #276]
.LVL9597:
.LBE19869:
.LBE19877:
.LBB19878:
.LBB19879:
	add	r2, sp, #296
.LBE19879:
.LBE19878:
.LBB19882:
.LBB19870:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #276]
.LBE19870:
.LBE19882:
.LBB19883:
.LBB19880:
	add	r3, sp, #296
	ldrh	r3, [r3]
	bic	r3, r3, #4048
	bic	r3, r3, #15
	orr	r3, r3, #32
	strh	r3, [r2]	@ movhi
.LBE19880:
.LBE19883:
.LBB19884:
.LBB19873:
	ldr	r3, .L9577+160
	str	r3, [sp, #280]
.LVL9598:
.LBE19873:
.LBE19884:
.LBB19885:
.LBI19885:
.LBB19886:
.LBE19886:
.LBE19885:
.LBB19888:
.LBB19889:
	str	r3, [sp, #300]
.LBE19889:
.LBE19888:
.LBB19891:
.LBB19866:
	ldr	r3, .L9577+164
	str	r3, [sp, #272]
.LBE19866:
.LBE19891:
.LBB19892:
.LBB19887:
	ldr	r3, .L9577+168
	str	r3, [sp, #292]
.LVL9599:
.LBE19887:
.LBE19892:
.LBB19893:
.LBI19878:
.LBB19881:
.LBE19881:
.LBE19893:
.LBB19894:
.LBI19888:
.LBB19890:
.LBE19890:
.LBE19894:
.LBB19895:
.LBI19874:
.LBB19876:
	b	.L9276
.LVL9600:
.L9550:
.LBE19876:
.LBE19895:
.LBE19919:
.LBE20162:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawShoujoBatch
.LVL9601:
	b	.L9260
.L9551:
.LVL9602:
.LBB20163:
.LBI20163:
.LBB20164:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r6, [fp, #3644]
.LVL9603:
	cmp	r3, #0
	beq	.L9288
.LVL9604:
	cmp	r3, #2
	bne	.L9290
.LVL9605:
.L9289:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r6, r3
	movne	r3, #6
	moveq	r3, #0
.L9291:
.LVL9606:
.LBB20165:
.LBI20165:
.LBB20166:
.LBE20166:
.LBE20165:
.LBB20168:
	mov	r5, #0
	add	r2, sp, #272
.LBE20168:
.LBB20177:
.LBB20167:
	mov	r4, r2
	str	r2, [sp, #72]
	ldr	r2, [r6, #12]
	add	r7, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r7, [sp, #68]
	str	r3, [r6, #12]
.LVL9607:
.LBE20167:
.LBE20177:
.LBB20178:
.L9292:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL9608:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB20169:
.LBB20170:
	ldr	r2, .L9579+4
.LBE20170:
.LBE20169:
	str	r3, [lr]
.LBB20174:
.LBI20169:
.LBB20171:
	mov	r3, #0
.LBE20171:
.LBE20174:
	add	r4, r4, #20
.LBB20175:
.LBB20172:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE20172:
.LBE20175:
	add	r5, r5, #1
.LVL9609:
	cmp	r5, #6
.LBB20176:
.LBB20173:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE20173:
.LBE20176:
.LVL9610:
	bne	.L9292
.LBE20178:
.LVL9611:
.LBB20179:
.LBI20179:
.LBB20180:
.LBE20180:
.LBE20179:
.LBB20183:
.LBB20181:
	ldr	r3, .L9579+8
.LBE20181:
.LBE20183:
	ldr	r0, [r8, #2312]
.LBB20184:
.LBB20182:
	str	r3, [sp, #272]
.LVL9612:
.LBE20182:
.LBE20184:
.LBB20185:
.LBI20185:
.LBB20186:
	ldr	r3, .L9579+12
	str	r3, [sp, #280]
.LVL9613:
.LBE20186:
.LBE20185:
	bl	C3D_BindProgram
.LVL9614:
.LBB20187:
	mov	ip, #0
.LBB20188:
.LBB20189:
.LBB20190:
.LBB20191:
.LBB20192:
	mov	lr, #1
.LBE20192:
.LBE20191:
.LBE20190:
.LBE20189:
	add	r3, r10, #22784
	ldrsb	r3, [r3, #12]
	ldr	r0, .L9579+16
	ldr	r2, .L9579+20
	add	r0, r3, r0
	add	r2, r2, r3, lsl #4
.LVL9615:
.L9293:
	and	r3, ip, #1
	add	r3, r10, r3, lsl #4
	add	r3, r3, #22528
	ldr	r5, [r3, #116]	@ float
	ldr	r4, [r3, #120]	@ float
	ldr	r1, [r3, #124]	@ float
.LBE20188:
	add	ip, ip, #1
.LVL9616:
.LBB20199:
	ldr	r3, [r3, #128]	@ float
.LBE20199:
	cmp	ip, #4
.LBB20200:
.LVL9617:
.LBB20198:
.LBI20189:
.LBB20197:
.LBB20195:
.LBI20191:
.LBB20193:
.LBE20193:
.LBE20195:
	str	r5, [r2, #12]	@ float
	str	r4, [r2, #8]	@ float
	str	r1, [r2, #4]	@ float
.LBB20196:
.LBB20194:
	strb	lr, [r0], #1
.LVL9618:
.LBE20194:
.LBE20196:
	str	r3, [r2], #16	@ float
.LVL9619:
.LBE20197:
.LBE20198:
.LBE20200:
	bne	.L9293
.LBE20187:
.LBB20201:
	mov	r4, #0
.LBE20201:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL9620:
	mov	r1, r6
	mov	r0, #1
	bl	C3D_TexBind
.LVL9621:
.LBB20202:
	ldr	r5, [sp, #72]
.LVL9622:
.L9294:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9623:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9624:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL9625:
	bne	.L9294
.LBE20202:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9295
.LVL9626:
.LBB20203:
.LBI20203:
.LBB20204:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9295
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L9571
.LVL9627:
.L9295:
.LBE20204:
.LBE20203:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL9628:
.L9296:
.LBB20205:
	mov	r4, #0
.LVL9629:
.L9297:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9630:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9631:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL9632:
	bne	.L9297
	b	.L9540
.LVL9633:
.L9288:
.LBE20205:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9289
.LVL9634:
.L9290:
.LBE20164:
.LBE20163:
.LBB20209:
.LBB19920:
.LBB19896:
	mov	r3, #0
	b	.L9291
.LVL9635:
.L9553:
.LBE19896:
.LBE19920:
.LBE20209:
.LBB20210:
.LBI20210:
.LBB20211:
.LBB20212:
	mov	r7, r4
	add	r2, sp, #272
.LBE20212:
	mov	r4, r2
.LBB20221:
.LBB20213:
.LBB20214:
	mov	r5, r7
	add	r3, sp, #152
.LBE20214:
.LBE20213:
.LBE20221:
	ldr	r6, [fp, #3644]
.LVL9636:
.LBB20222:
	str	r3, [sp, #76]
	str	r2, [sp, #72]
.LBE20222:
	str	r3, [sp, #68]
.LVL9637:
.L9309:
.LBB20223:
	mov	r0, r7
	bl	C3D_GetTexEnv
.LVL9638:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r4, r4, #20
	str	r3, [lr]
.LBB20218:
.LBI20213:
.LBB20215:
	ldr	r3, .L9579+4
.LBE20215:
.LBE20218:
	add	r7, r7, #1
.LVL9639:
.LBB20219:
.LBB20216:
	str	r3, [r4, #-20]
	mvn	r3, #0
.LBE20216:
.LBE20219:
	cmp	r7, #6
.LBB20220:
.LBB20217:
	stmdb	r4, {r3, r5}
	str	r5, [r4, #-16]
	str	r5, [r4, #-12]
.LBE20217:
.LBE20220:
.LVL9640:
	bne	.L9309
.LBE20223:
	ldrb	r7, [r8, #2401]	@ zero_extendqisi2
.LVL9641:
	cmp	r7, #1
	beq	.L9572
	cmp	r7, #2
	str	r5, [sp]
	beq	.L9573
.LVL9642:
.LBB20224:
.LBI20224:
.LBB20225:
.LBE20225:
.LBE20224:
.LBB20228:
.LBI20228:
.LBB20229:
	mov	r4, #1
.LBE20229:
.LBE20228:
	mov	r1, #0
.LBB20232:
.LBB20226:
	ldr	r3, .L9579+24
.LBE20226:
.LBE20232:
.LBB20233:
.LBB20230:
	add	r0, sp, #280
.LBE20230:
.LBE20233:
	mov	r2, #4
.LBB20234:
.LBB20227:
	str	r3, [sp, #272]
.LBE20227:
.LBE20234:
	str	r4, [sp, #4]
	mov	r3, #2
.LBB20235:
.LBB20231:
	strh	r4, [r0]	@ movhi
.LVL9643:
.LBE20231:
.LBE20235:
	mov	r0, r1
	bl	C3D_AlphaBlend
.LVL9644:
	ldr	r6, [sp, #100]
.LVL9645:
	add	r5, r10, #22784
	ldr	r0, [r6, #536]
	bl	C3D_BindProgram
.LVL9646:
.LBB20236:
.LBB20237:
	mov	r1, #1065353216
	mov	r2, #0
.LBE20237:
.LBE20236:
	add	ip, r6, #540
	ldrsb	ip, [ip]
.LVL9647:
.LBB20247:
.LBI20236:
.LBB20244:
.LBB20238:
.LBI20238:
.LBB20239:
.LBE20239:
.LBE20238:
	ldr	r3, .L9579+20
.LBB20242:
.LBB20240:
	ldr	lr, .L9579+16
.LBE20240:
.LBE20242:
	add	r3, r3, ip, lsl #4
.LBE20244:
.LBE20247:
	mov	r0, #0
.LBB20248:
.LBB20245:
	str	r1, [r3, #12]	@ float
	str	r1, [r3, #8]	@ float
.LBE20245:
.LBE20248:
	add	r1, r5, #112
.LBB20249:
.LBB20246:
.LBB20243:
.LBB20241:
	strb	r4, [lr, ip]
.LVL9648:
.LBE20241:
.LBE20243:
	str	r2, [r3, #4]	@ float
	str	r2, [r3]	@ float
.LVL9649:
.LBE20246:
.LBE20249:
	bl	C3D_TexBind
.LVL9650:
	mov	r0, r4
	add	r1, r5, #136
	bl	C3D_TexBind
.LVL9651:
.L9313:
.LBB20250:
	mov	r4, #0
	ldr	r5, [sp, #72]
.LVL9652:
.L9315:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9653:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9654:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL9655:
	bne	.L9315
.LBE20250:
.LBB20251:
	mov	r4, #0
.LVL9656:
.LBE20251:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL9657:
.LBB20252:
	ldr	r5, [sp, #76]
.LVL9658:
.L9316:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9659:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9660:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL9661:
	bne	.L9316
.LBE20252:
	cmp	r7, #2
	beq	.L9317
.LVL9662:
.LBB20253:
	mov	r1, #0
	ldr	r3, .L9579+28
.LBE20253:
	ldr	r0, [fp, #3768]
.LBB20254:
	str	r1, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL9663:
	str	r1, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL9664:
.LBE20254:
	bl	C3D_BindProgram
.LVL9665:
.L9317:
	ldrb	r3, [r8, #2401]	@ zero_extendqisi2
	cmp	r3, #1
	beq	.L9318
	mov	r0, r10
	bl	applyBlend
.LVL9666:
.L9318:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L9260
.L9552:
.LBE20211:
.LBE20210:
.LVL9667:
.LBB20337:
.LBI20337:
.LBB20338:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL9668:
	cmp	r3, #0
	beq	.L9299
.LVL9669:
	cmp	r3, #2
	bne	.L9301
.LVL9670:
.L9300:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r1, r3
	movne	r3, #6
	moveq	r3, #0
.L9302:
.LVL9671:
.LBB20339:
.LBI20339:
.LBB20340:
	add	r7, sp, #272
.LBE20340:
.LBE20339:
.LBB20342:
	mov	r5, #0
.LBE20342:
.LBB20351:
.LBB20341:
	mov	r4, r7
	ldr	r2, [r1, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r1, #12]
.LVL9672:
.LBE20341:
.LBE20351:
.LBB20352:
.L9303:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL9673:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB20343:
.LBB20344:
	ldr	r2, .L9579+4
.LBE20344:
.LBE20343:
	str	r3, [lr]
.LBB20348:
.LBI20343:
.LBB20345:
	mov	r3, #0
.LBE20345:
.LBE20348:
	add	r4, r4, #20
.LBB20349:
.LBB20346:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE20346:
.LBE20349:
	add	r5, r5, #1
.LVL9674:
	cmp	r5, #6
.LBB20350:
.LBB20347:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE20347:
.LBE20350:
.LVL9675:
	bne	.L9303
.LBE20352:
.LVL9676:
.LBB20353:
.LBI20353:
.LBB20354:
.LBE20354:
.LBE20353:
.LBB20356:
.LBI20356:
.LBB20357:
.LBE20357:
.LBE20356:
.LBB20359:
.LBI20359:
.LBB20360:
.LBE20360:
.LBE20359:
.LBB20363:
.LBB20364:
	mov	r1, #62
.LBE20364:
.LBE20363:
.LBB20367:
.LBB20361:
	mov	r3, #2
.LBE20361:
.LBE20367:
.LBB20368:
.LBB20369:
	mov	r2, #253
.LBE20369:
.LBE20368:
.LBB20372:
.LBB20365:
	add	r0, sp, #292
	strh	r1, [r0]	@ movhi
.LBE20365:
.LBE20372:
.LBB20373:
.LBB20362:
	add	r1, sp, #288
	strh	r3, [r1]	@ movhi
.LVL9677:
.LBE20362:
.LBE20373:
.LBB20374:
.LBB20375:
	add	r1, sp, #308
	strh	r3, [r1]	@ movhi
.LBE20375:
.LBE20374:
.LBB20377:
.LBB20370:
	add	r1, sp, #312
	strh	r2, [r1]	@ movhi
.LBE20370:
.LBE20377:
.LBB20378:
.LBB20379:
	add	r1, sp, #372
	strh	r2, [r1, #2]	@ movhi
.LBE20379:
.LBE20378:
.LBB20382:
.LBB20383:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE20383:
.LBE20382:
.LBB20385:
.LBB20386:
	add	r2, sp, #328
	strh	r3, [r2]	@ movhi
.LBE20386:
.LBE20385:
.LBB20388:
.LBB20389:
	mov	r3, #5
	add	r2, sp, #300
	strh	r3, [r2]	@ movhi
.LBE20389:
.LBE20388:
.LBB20391:
.LBB20392:
	ldr	r3, [sp, #336]
.LBE20392:
.LBE20391:
.LBB20395:
	mov	r4, #0
.LBE20395:
.LBB20396:
.LBB20393:
	bic	r3, r3, #16449536
	bic	r3, r3, #53248
	orr	r3, r3, #270336
	str	r3, [sp, #336]
.LBE20393:
.LBE20396:
.LBB20397:
.LBB20398:
	ldr	r3, [sp, #376]
.LBE20398:
.LBE20397:
.LBB20401:
.LBB20380:
	add	r1, r1, #2
.LBE20380:
.LBE20401:
.LBB20402:
.LBB20399:
	bic	r3, r3, #16646144
	bic	r3, r3, #61440
	orr	r3, r3, #65536
	str	r3, [sp, #376]
.LBE20399:
.LBE20402:
.LBB20403:
.LBB20404:
	ldr	r3, [sp, #356]
	and	r3, r3, #-16777216
	orr	r3, r3, #25088
	str	r3, [sp, #356]
.LBE20404:
.LBE20403:
.LBB20406:
.LBB20407:
	ldr	r3, .L9579+32
	str	r3, [sp, #340]
.LBE20407:
.LBE20406:
.LBB20409:
.LBB20410:
	str	r3, [sp, #348]
.LBE20410:
.LBE20409:
.LBB20412:
.LBB20355:
	ldr	r3, .L9579+36
	str	r3, [sp, #272]
.LVL9678:
.LBE20355:
.LBE20412:
.LBB20413:
.LBB20358:
	ldr	r3, .L9579+40
	str	r3, [sp, #280]
.LVL9679:
.LBE20358:
.LBE20413:
.LBB20414:
.LBI20414:
.LBB20415:
	ldr	r3, [r8, #2284]
	str	r3, [sp, #284]
.LVL9680:
.LBE20415:
.LBE20414:
.LBB20416:
.LBI20363:
.LBB20366:
.LBE20366:
.LBE20416:
.LBB20417:
.LBI20388:
.LBB20390:
.LBE20390:
.LBE20417:
.LBB20418:
.LBI20374:
.LBB20376:
.LBE20376:
.LBE20418:
.LBB20419:
.LBI20419:
.LBB20420:
	ldr	r3, [r8, #2288]
	str	r3, [sp, #304]
.LVL9681:
.LBE20420:
.LBE20419:
.LBB20421:
.LBI20368:
.LBB20371:
.LBE20371:
.LBE20421:
.LBB20422:
.LBI20382:
.LBB20384:
.LBE20384:
.LBE20422:
.LBB20423:
.LBI20385:
.LBB20387:
.LBE20387:
.LBE20423:
.LBB20424:
.LBI20424:
.LBB20425:
.LBE20425:
.LBE20424:
.LBB20427:
.LBI20406:
.LBB20408:
.LBE20408:
.LBE20427:
.LBB20428:
.LBI20409:
.LBB20411:
.LBE20411:
.LBE20428:
.LBB20429:
.LBI20391:
.LBB20394:
.LBE20394:
.LBE20429:
.LBB20430:
.LBI20430:
.LBB20431:
.LBE20431:
.LBE20430:
.LBB20433:
.LBI20403:
.LBB20405:
.LBE20405:
.LBE20433:
.LBB20434:
.LBI20434:
.LBB20435:
.LBE20435:
.LBE20434:
.LBB20437:
.LBB20426:
	ldr	r3, .L9579+44
	str	r3, [sp, #332]
.LBE20426:
.LBE20437:
.LBB20438:
.LBB20432:
	add	r3, r3, #3552
	add	r3, r3, #4
	str	r3, [sp, #352]
.LBE20432:
.LBE20438:
.LBB20439:
.LBB20436:
	ldr	r3, .L9579+48
	str	r3, [sp, #360]
.LVL9682:
.LBE20436:
.LBE20439:
.LBB20440:
.LBI20440:
.LBB20441:
.LBE20441:
.LBE20440:
.LBB20443:
.LBI20443:
.LBB20444:
	ldr	r3, [r8, #2292]
	str	r3, [sp, #364]
.LVL9683:
.LBE20444:
.LBE20443:
.LBB20445:
.LBI20445:
.LBB20446:
.LBE20446:
.LBE20445:
.LBB20448:
.LBI20378:
.LBB20381:
.LBE20381:
.LBE20448:
.LBB20449:
.LBI20397:
.LBB20400:
.LBE20400:
.LBE20449:
.LBB20450:
.LBB20442:
	ldr	r3, .L9579+52
	str	r3, [sp, #370]	@ unaligned
.LBE20442:
.LBE20450:
.LBB20451:
.LBB20447:
	ldr	r3, .L9579+12
	str	r3, [sp, #380]
.LVL9684:
.LBE20447:
.LBE20451:
.LBB20452:
.L9304:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9685:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9686:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL9687:
	bne	.L9304
.LBE20452:
	mov	r1, #1
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL9688:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9305
.LVL9689:
.LBB20453:
.LBI20453:
.LBB20454:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9305
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L9574
.LVL9690:
.L9305:
.LBE20454:
.LBE20453:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL9691:
.L9306:
	mov	r0, #3
	ldrb	r1, [r8, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL9692:
.LBB20455:
	mov	r4, #0
.LVL9693:
.L9307:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9694:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9695:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL9696:
	bne	.L9307
	b	.L9318
.LVL9697:
.L9569:
.LBE20455:
.LBE20338:
.LBE20337:
.LBB20458:
.LBB19921:
.LBB19897:
.LBI19897:
.LBB19898:
.LBE19898:
.LBE19897:
.LBB19900:
.LBB19901:
	ldr	r3, [sp, #296]
.LVL9698:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #296]
.LVL9699:
.LBE19901:
.LBE19900:
.LBB19903:
.LBB19904:
	ldr	r3, .L9579+12
	str	r3, [sp, #280]
.LBE19904:
.LBE19903:
.LBB19906:
.LBB19907:
	str	r3, [sp, #300]
.LBE19907:
.LBE19906:
.LBB19909:
.LBB19899:
	ldr	r3, .L9579+56
	str	r3, [sp, #272]
.LVL9700:
.LBE19899:
.LBE19909:
.LBB19910:
.LBI19903:
.LBB19905:
.LBE19905:
.LBE19910:
.LBB19911:
.LBI19911:
.LBB19912:
.LBE19912:
.LBE19911:
.LBB19914:
.LBI19900:
.LBB19902:
.LBE19902:
.LBE19914:
.LBB19915:
.LBI19906:
.LBB19908:
.LBE19908:
.LBE19915:
.LBB19916:
.LBB19913:
	ldr	r3, .L9579+60
	str	r3, [sp, #292]
	b	.L9276
.LVL9701:
.L9570:
.LBE19913:
.LBE19916:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL9702:
	b	.L9281
.LVL9703:
.L9566:
.LBE19921:
.LBE20458:
	bl	drawHologramBatch
.LVL9704:
	b	.L9260
.LVL9705:
.L9565:
	bl	drawTexScrollBatch
.LVL9706:
	b	.L9260
.LVL9707:
.L9559:
.LBB20459:
.LBB20150:
.LBB20145:
.LBB20141:
.LBB20135:
.LBB20128:
.LBB20122:
.LBB20117:
.LBB20112:
	mov	r0, #121
	mov	fp, #1
	b	.L9235
.LVL9708:
.L9528:
.LBE20112:
.LBE20117:
.LBE20122:
.LBE20128:
.LBE20135:
.LBE20141:
.LBE20145:
.LBE20150:
.LBE20459:
.LBB20460:
.LBB20021:
.LBB20020:
.LBB19981:
.LBB19979:
	cmp	r3, #255
.LBB19976:
.LBB19971:
.LBB19966:
.LBB19963:
	movne	r5, #255
.LBE19963:
.LBE19966:
.LBE19971:
.LBE19976:
	bne	.L9358
.LVL9709:
.L9334:
.LBB19977:
.LBB19972:
.LBB19967:
.LBB19964:
	mov	r3, #-16777216
	b	.L9359
.LVL9710:
.L9527:
.LBE19964:
.LBE19967:
.LBE19972:
.LBE19977:
	cmp	r3, #0
	bne	.L9358
.LVL9711:
.L9332:
.LBB19978:
.LBB19973:
.LBB19968:
.LBB19965:
	mov	r3, #0
	b	.L9359
.LVL9712:
.L9555:
.LBE19965:
.LBE19968:
.LBE19973:
.LBE19978:
.LBE19979:
.LBE19981:
.LBE20020:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL9713:
	b	.L9338
.LVL9714:
.L9299:
.LBE20021:
.LBE20460:
.LBB20461:
.LBB20456:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9300
.LVL9715:
.L9301:
.LBE20456:
.LBE20461:
.LBB20462:
.LBB20207:
.LBB20206:
	mov	r3, #0
	b	.L9302
.LVL9716:
.L9215:
.LBE20206:
.LBE20207:
.LBE20462:
.LBB20463:
.LBB20151:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	movne	r1, #1
	strne	r1, [sp, #76]
	bne	.L9217
	b	.L9213
.LVL9717:
.L9365:
.LBB20146:
	mov	r1, #1
	b	.L9216
.LVL9718:
.L9320:
.LBE20146:
.LBE20151:
.LBE20463:
.LBB20464:
	cmp	r3, #0
	beq	.L9340
.LVL9719:
	cmp	r3, #2
	bne	.L9342
.LVL9720:
.L9341:
	add	r3, r10, #15808
	add	r3, r3, #56
	subs	r3, r7, r3
	movne	r3, #1
.L9343:
.LVL9721:
.LBB20465:
.LBI20465:
.LBB20466:
	ldr	r2, [r7, #12]
.LBE20466:
.LBE20465:
	ldrb	r5, [fp, #3772]	@ zero_extendqisi2
.LBB20469:
.LBB20467:
	rsb	r3, r3, #0
.LVL9722:
	and	r3, r3, #6
.LVL9723:
	bic	r2, r2, #6
	orr	r3, r2, r3
.LBE20467:
.LBE20469:
	cmp	r5, #0
.LBB20470:
.LBB20468:
	str	r3, [r7, #12]
.LVL9724:
.LBE20468:
.LBE20470:
	beq	.L9344
	ldr	r2, [fp, #3768]
	ldr	r3, [fp, #424]
	cmp	r2, r3
	beq	.L9345
.LVL9725:
.LBB20471:
	ldr	r3, .L9579+64
	ldrb	r2, [r3, #-1187]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L9575
.L9346:
.LBE20471:
	ldr	r0, [fp, #424]
	bl	C3D_BindProgram
.LVL9726:
.L9344:
	mov	r4, r5
.L9345:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	sub	r3, r3, #12
	cmp	r3, #1
	bls	.L9347
.L9349:
	mov	r6, #1
.L9348:
.LVL9727:
.LBB20472:
	mov	r5, #0
.LBB20473:
	add	r7, r10, #20992
	add	r7, r7, #124
.LVL9728:
.L9355:
.LBE20473:
	cmp	r6, #1
	beq	.L9350
.LBB20474:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL9729:
	ldrb	r2, [r7, r5]	@ zero_extendqisi2
	mov	r1, #1
	cmp	r2, #0
	movne	r2, #1
	lslne	r2, r2, r5
	cmp	r5, #0
	ldrbeq	r3, [r8, #639]	@ zero_extendqisi2
	mov	r0, #0
	orreq	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL9730:
.L9350:
.LBE20474:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3644]
	cmp	r3, #0
	beq	.L9353
.LVL9731:
.LBB20475:
.LBI20475:
.LBB20476:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9353
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L9576
.LVL9732:
.L9353:
.LBE20476:
.LBE20475:
	mov	r0, r10
	ldr	r3, [sp, #64]
	ldr	r2, [fp, #3608]
	bl	drawWithTexture
.LVL9733:
.L9354:
	add	r5, r5, #1
.LVL9734:
	cmp	r6, r5
	bne	.L9355
.LBE20472:
	cmp	r6, #1
	beq	.L9356
	mov	r5, #0
.LVL9735:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL9736:
.LBB20477:
.LBI20477:
.LBB20478:
	mov	r1, #1
	ldrb	r2, [r8, #638]	@ zero_extendqisi2
	ldrb	r3, [r8, #637]	@ zero_extendqisi2
	lsl	r2, r2, #2
	orr	r2, r2, r3, lsl r1
	ldrb	r3, [r8, #636]	@ zero_extendqisi2
	mov	r0, r5
	orr	r2, r2, r3
	ldrb	r3, [r8, #639]	@ zero_extendqisi2
	orr	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL9737:
.L9356:
.LBE20478:
.LBE20477:
	cmp	r4, #0
	beq	.L9260
	ldr	r0, [fp, #3768]
	bl	C3D_BindProgram
.LVL9738:
	b	.L9260
.LVL9739:
.L9576:
.LBB20479:
	mov	r0, #0
	bl	C3D_TexBind
.LVL9740:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawBothEyes
.LVL9741:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L9354
.LVL9742:
.L9347:
.LBE20479:
	ldrb	r3, [r8, #1624]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9349
	ldrb	r3, [r8, #1625]	@ zero_extendqisi2
	cmp	r3, #0
	moveq	r6, #3
	movne	r6, #1
	b	.L9348
.LVL9743:
.L9340:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9341
.LVL9744:
.L9342:
	mov	r3, #0
	b	.L9343
.LVL9745:
.L9575:
.LBB20480:
	mov	r2, #1
	ldr	r0, .L9579+68
	strb	r2, [r3, #-1187]
	bl	logWarn
.LVL9746:
	b	.L9346
.LVL9747:
.L9554:
.LBE20480:
.LBE20464:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawMultiBatch
.LVL9748:
	b	.L9260
.LVL9749:
.L9573:
.LBB20481:
.LBB20336:
.LBB20255:
.LBI20255:
.LBB20256:
.LBE20256:
.LBE20255:
	mov	r3, #1
	mov	r1, #0
	mov	r2, r3
	mov	r0, r1
	str	r3, [sp, #4]
.LBB20258:
.LBB20257:
	str	r5, [sp, #272]
.LVL9750:
.LBE20257:
.LBE20258:
	bl	C3D_AlphaBlend
.LVL9751:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL9752:
	b	.L9313
.L9572:
.LBB20259:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBB20260:
.LBB20261:
	mov	r2, #8
.LBE20261:
.LBE20260:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
.LBB20264:
.LBB20265:
	mov	r4, #1
.LBE20265:
.LBE20264:
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB20268:
.LBB20269:
	ldr	r1, [r6, #12]
.LBE20269:
.LBE20268:
	lsrne	r3, r3, #5
.LVL9753:
.LBB20271:
.LBI20268:
.LBB20270:
	rsb	r3, r3, #0
.LVL9754:
	bic	r1, r1, #6
	and	r3, r3, #6
.LVL9755:
	orr	r3, r1, r3
	str	r3, [r6, #12]
.LVL9756:
.LBE20270:
.LBE20271:
.LBB20272:
.LBI20272:
.LBB20273:
.LBE20273:
.LBE20272:
.LBB20275:
.LBI20264:
.LBB20266:
.LBE20266:
.LBE20275:
	ldrb	r3, [r8, #2412]	@ zero_extendqisi2
	lsl	r3, r3, r2
	orr	r3, r3, #-16777216
.LBB20276:
.LBB20277:
	str	r3, [sp, #324]
.LBE20277:
.LBE20276:
.LBB20279:
.LBB20274:
	ldr	r3, .L9579+72
	str	r3, [sp, #272]
.LBE20274:
.LBE20279:
.LBB20280:
.LBB20267:
	add	r3, sp, #280
	strh	r4, [r3]	@ movhi
.LVL9757:
.LBE20267:
.LBE20280:
.LBB20281:
.LBI20281:
.LBB20282:
.LBE20282:
.LBE20281:
.LBB20285:
.LBB20262:
	add	r3, sp, #300
	strh	r2, [r3]	@ movhi
.LBE20262:
.LBE20285:
.LBB20286:
.LBB20287:
	add	r3, sp, #320
	strh	r2, [r3]	@ movhi
.LBE20287:
.LBE20286:
.LBB20289:
.LBB20283:
	ldr	r3, .L9579+76
.LBE20283:
.LBE20289:
.LBB20290:
.LBB20291:
	add	r2, sp, #292
.LBE20291:
.LBE20290:
.LBB20293:
.LBB20284:
	str	r3, [sp, #284]
.LVL9758:
.LBE20284:
.LBE20293:
.LBB20294:
.LBI20290:
.LBB20292:
	ldr	r3, .L9579+80
	strh	r3, [r2]	@ movhi
.LVL9759:
.LBE20292:
.LBE20294:
.LBB20295:
.LBI20260:
.LBB20263:
.LBE20263:
.LBE20295:
.LBB20296:
.LBI20296:
.LBB20297:
	ldr	r3, .L9579+84
.LBE20297:
.LBE20296:
.LBB20299:
.LBB20300:
	add	r2, sp, #312
.LVL9760:
.LBE20300:
.LBE20299:
.LBB20302:
.LBB20298:
	str	r3, [sp, #304]
.LVL9761:
.LBE20298:
.LBE20302:
.LBB20303:
.LBI20299:
.LBB20301:
	ldr	r3, .L9579+88
	strh	r3, [r2]	@ movhi
.LVL9762:
.LBE20301:
.LBE20303:
.LBB20304:
.LBI20286:
.LBB20288:
.LBE20288:
.LBE20304:
.LBB20305:
.LBI20276:
.LBB20278:
.LBE20278:
.LBE20305:
.LBB20306:
.LBI20306:
.LBB20307:
	ldr	r3, .L9579+4
	str	r3, [sp, #332]
.LVL9763:
.LBE20307:
.LBE20306:
.LBB20308:
.LBI20308:
.LBB20309:
	ldr	r3, .L9579+12
	str	r3, [sp, #340]
.LVL9764:
.LBE20309:
.LBE20308:
	ldr	r3, [sp, #100]
	ldr	r0, [r3, #536]
	bl	C3D_BindProgram
.LVL9765:
	add	r3, r8, #2400
.LBB20310:
.LBB20311:
	mov	lr, #1065353216
.LBE20311:
.LBE20310:
	vldr.32	s15, [r3, #8]
.LBB20322:
.LBB20316:
	vldr.32	s13, .L9579
.LBE20316:
.LBE20322:
	vldr.32	s14, [r3, #4]
.LVL9766:
	ldr	r3, [sp, #100]
.LBB20323:
.LBB20317:
	ldr	r2, .L9579+20
.LBE20317:
.LBE20323:
	add	ip, r3, #540
	ldrsb	r3, [ip]
.LVL9767:
.LBB20324:
.LBI20310:
.LBB20318:
.LBB20312:
.LBI20312:
.LBB20313:
	ldr	r1, .L9579+16
.LBE20313:
.LBE20312:
.LBE20318:
.LBE20324:
	ldrsb	ip, [ip, #1]
.LBB20325:
.LBB20319:
.LBB20315:
.LBB20314:
	strb	r4, [r1, r3]
.LVL9768:
.LBE20314:
.LBE20315:
.LBE20319:
.LBE20325:
	mov	r0, #0
.LBB20326:
.LBB20320:
	add	r3, r2, r3, lsl #4
.LVL9769:
.LBE20320:
.LBE20326:
.LBB20327:
.LBB20328:
.LBB20329:
.LBB20330:
	strb	r4, [r1, ip]
.LBE20330:
.LBE20329:
	add	ip, r2, ip, lsl #4
.LBE20328:
.LBE20327:
	mov	r1, r6
.LBB20334:
.LBB20321:
	vstr.32	s14, [r3, #4]
	vstr.32	s13, [r3]
	str	lr, [r3, #12]	@ float
	str	lr, [r3, #8]	@ float
.LVL9770:
.LBE20321:
.LBE20334:
.LBB20335:
.LBI20327:
.LBB20333:
.LBB20332:
.LBI20329:
.LBB20331:
.LBE20331:
.LBE20332:
	vstr.32	s15, [ip, #4]
	vstr.32	s13, [ip]
	str	lr, [ip, #12]	@ float
	str	lr, [ip, #8]	@ float
.LVL9771:
.LBE20333:
.LBE20335:
	bl	C3D_TexBind
.LVL9772:
	mov	r1, r6
	mov	r0, r4
	bl	C3D_TexBind
.LVL9773:
	mov	r1, r6
	mov	r0, #2
	bl	C3D_TexBind
.LVL9774:
	b	.L9313
.LVL9775:
.L9571:
.LBE20259:
.LBE20336:
.LBE20481:
.LBB20482:
.LBB20208:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL9776:
	b	.L9296
.LVL9777:
.L9574:
.LBE20208:
.LBE20482:
.LBB20483:
.LBB20457:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL9778:
	b	.L9306
.LVL9779:
.L9364:
.LBE20457:
.LBE20483:
.LBB20484:
.LBB20152:
	mov	r1, #0
	b	.L9216
.LVL9780:
.L9244:
.LBB20147:
.LBB20142:
.LBB20136:
.LBB20129:
	ldr	r3, .L9579+92
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
	b	.L9242
.L9580:
	.align	2
.L9579:
	.word	0
	.word	983055
	.word	196612
	.word	65537
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	917571
	.word	__C3D_Context
	.word	131074
	.word	196835
	.word	65541
	.word	16711935
	.word	131076
	.word	983042
	.word	196611
	.word	6226015
	.word	.LANCHOR12
	.word	.LC308
	.word	196836
	.word	-16776961
	.word	4069
	.word	-65536
	.word	4067
	.word	.LC303
.LBE20129:
.LBE20136:
.LBE20142:
.LBE20147:
.LBE20152:
.LBE20484:
.LFE442:
	.size	flushBatch, .-flushBatch
presentBottom:
.LVL18090:
.LFB1053:
	@ args = 0, pretend = 0, frame = 72
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10}
	add	r5, r0, #12288
	ldr	r10, [r5, #440]
	sub	sp, sp, #84
	cmp	r10, #0
	beq	.L17499
	ldrb	r4, [r5, #3560]	@ zero_extendqisi2
	cmp	r4, #0
	beq	.L17619
.LVL18091:
.L17499:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL18092:
.L17619:
	str	r2, [sp, #8]
.LBB30568:
.LBB30569:
	ldrb	r2, [r5, #3204]	@ zero_extendqisi2
.LVL18093:
	mov	r9, r1
	cmp	r2, #0
	mov	r6, r0
.LBE30569:
.LBE30568:
.LVL18094:
.LBB30618:
.LBI30568:
.LBB30612:
	beq	.L17501
.LVL18095:
	ldr	r0, [r5, #3324]
.LVL18096:
	cmp	r0, #0
	strbeq	r0, [r5, #3204]
	beq	.L17501
	ldr	fp, [r0, #-16]
.LVL18097:
.LBE30612:
.LBE30618:
	vldr.32	s7, [r1, #4]	@ int
.LBB30619:
.LBB30613:
.LBB30570:
	cmp	fp, #0
.LBE30570:
.LBE30613:
.LBE30619:
	vldr.32	s6, [r1, #8]	@ int
.LBB30620:
.LBB30614:
	strb	r4, [r5, #3204]
.LBB30572:
.LVL18098:
	ble	.L17501
.LBE30572:
	vldr.32	s11, .L17627
	vldr.32	s18, .L17627+4
	vmov.f32	s8, s11
	vmov.f32	s10, s18
	add	r0, r0, #20
	add	r8, sp, #64
	add	r7, sp, #48
.LVL18099:
.L17503:
.LBB30573:
.LBB30571:
	add	r1, r0, #16
	stm	sp, {r7, r8}
	add	r3, sp, #44
	add	r2, sp, #40
	bl	recOpBounds
.LVL18100:
	vldr.32	s12, [sp, #40]
.LVL18101:
	vldr.32	s13, [sp, #44]
	vcmpe.f32	s12, s10
	vldr.32	s14, [sp, #48]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s18
	vldr.32	s15, [sp, #64]
	vmovle.f32	s10, s12
.LVL18102:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s8, s14
	vmovle.f32	s18, s13
.LVL18103:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s15
	vmovle.f32	s8, s14
.LVL18104:
	vmrs	APSR_nzcv, FPSCR
.LBE30571:
	add	r4, r4, #1
.LVL18105:
	vmovle.f32	s11, s15
.LVL18106:
	cmp	fp, r4
	add	r0, r0, #72
	bne	.L17503
.LBE30573:
.LVL18107:
	vldr.32	s13, .L17627+8
	vcmpe.f32	s10, #0
	vcvt.f32.s32	s15, s7
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s18, s13
	vcvt.f32.s32	s14, s6
	vmovle.f32	s10, s13
.LVL18108:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s8
	vmovle.f32	s18, s13
.LVL18109:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s11
	vmovle.f32	s8, s15
.LVL18110:
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s11, s14
.LVL18111:
	vcmpe.f32	s18, s11
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s10, s8
	movge	r2, #1
	movlt	r2, #0
	vmrs	APSR_nzcv, FPSCR
	orrge	r2, r2, #1
	cmp	r2, #0
	bne	.L17501
.LVL18112:
	vsub.f32	s14, s8, s10
	vldr.32	s13, .L17627+12
	vcmpe.f32	s14, s13
	vmrs	APSR_nzcv, FPSCR
	ble	.L17612
	vldr.32	s13, .L17627+44
	vdiv.f32	s16, s13, s14
.LVL18113:
.L17511:
	vsub.f32	s11, s11, s18
.LVL18114:
	vldr.32	s14, .L17627+48
	vmul.f32	s13, s11, s16
	vcmpe.f32	s13, s14
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s19, s13
	vdivgt.f32	s16, s14, s11
.LVL18115:
	vmulgt.f32	s19, s11, s16
.L17513:
	vldr.32	s13, .L17627+44
	vmov.f32	s0, s13
	vldr.32	s14, .L17627+40
	vmls.f32	s0, s15, s16
	vmul.f32	s0, s0, s14
	vstr.32	s8, [sp, #12]	@ int
	vstr.32	s10, [sp, #8]	@ int
.LVL18116:
	vstr.32	s13, [sp, #16]	@ int
	bl	floorf
.LVL18117:
	vldr.32	s10, [sp, #8]	@ int
	vmul.f32	s14, s10, s16
	vadd.f32	s15, s0, s14
	vcmpe.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s17, s0
.LVL18118:
	vldr.32	s8, [sp, #12]	@ int
	bmi	.L17515
	vmov.f32	s15, s0
	vldr.32	s13, [sp, #16]	@ int
	vmla.f32	s15, s8, s16
	vcmpe.f32	s15, s13
	vmrs	APSR_nzcv, FPSCR
	bgt	.L17515
.LVL18119:
.L17516:
	vmul.f32	s0, s18, s16
	bl	floorf
.LVL18120:
	ldrb	r9, [r5, #3480]	@ zero_extendqisi2
.LVL18121:
	vmov.f32	s18, s0
.LVL18122:
	cmp	r9, #0
	vldr.32	s15, .L17627+48
	bne	.L17620
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L17627+40
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL18123:
.LBB30574:
.LBB30575:
	mov	r2, #1
	mov	r3, #2
.LBE30575:
.LBE30574:
	add	r1, r5, #3488
	vstr.32	s0, [r1]
.LBB30578:
.LBB30576:
	mov	r0, r6
	strb	r2, [r5, #3480]
	strb	r9, [r5, #2932]
	strb	r3, [r5, #2956]
.LBE30576:
.LBE30578:
	vsub.f32	s18, s0, s18
.LVL18124:
.LBB30579:
.LBI30574:
.LBB30577:
	bl	applyBottomBacklight
.LVL18125:
.LBE30577:
.LBE30579:
	ldr	r10, [r5, #440]
.L17560:
	ldr	r2, [r5, #3500]
	sub	r1, r2, #1
	cmp	r1, #59
	bhi	.L17520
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
.L17520:
	mov	r2, #18
	mov	r3, #0
	str	r2, [r5, #3484]
	ldr	r2, [r5, #3492]
	str	r3, [r5, #3500]
	add	r2, r2, #1
	str	r2, [r5, #3492]
.LVL18126:
.LBB30580:
.LBI30580:
.LBB30581:
	mov	r1, #3
	mov	r2, #255
	add	r0, r10, #8
	bl	C3D_FrameBufClear
.LVL18127:
.LBE30581:
.LBE30580:
.LBB30582:
.LBI30582:
.LBB30583:
	add	r3, r6, #16384
	str	r3, [sp, #8]
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L17522
.LVL18128:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18129:
.L17522:
.LBE30583:
.LBE30582:
	mov	r0, r6
	bl	copyState
.LVL18130:
	mov	r0, r6
	bl	screenProjection
.LVL18131:
	mov	r9, #1
	mov	r3, #7
	mov	r1, #0
	mov	r2, #6
	mov	r0, r1
	str	r3, [sp, #4]
	str	r9, [sp]
	bl	C3D_AlphaBlend
.LVL18132:
	mov	r1, #0
	mov	r10, r1
.LBB30584:
	mov	fp, r10
.LVL18133:
.LBE30584:
	add	r3, r6, #20480
	ldrb	ip, [r3, #1616]	@ zero_extendqisi2
	add	r2, r6, #24576
	add	r0, r6, #28672
	str	ip, [sp, #24]
.LVL18134:
	ldrb	ip, [r2, #1464]	@ zero_extendqisi2
	strb	r1, [r3, #1616]
	strb	r1, [r2, #1464]
	str	r1, [r0, #544]
	ldr	r1, [sp, #8]
	str	ip, [sp, #28]
.LVL18135:
	strb	r9, [r1, #3416]
.LBB30600:
.LVL18136:
	str	r3, [sp, #32]
	str	r2, [sp, #36]
.LVL18137:
.L17534:
.LBB30585:
	mov	r0, r7
	mov	r1, r8
	ldr	r2, [r5, #3324]
	add	r9, r2, r10
.LVL18138:
.LBB30586:
	add	r3, r9, #20
	add	ip, r9, #36
.LVL18139:
.L17523:
	vldmia.32	r3!, {s14}
	vmov.f32	s15, s17
	vmla.f32	s15, s16, s14
	vstmia.32	r0!, {s15}
	vmov.f32	s15, s18
	vldr.32	s14, [r3, #12]
	vmla.f32	s15, s16, s14
	cmp	r3, ip
	vstmia.32	r1!, {s15}
	bne	.L17523
.LBE30586:
.LVL18140:
.LBB30587:
.LBI30587:
.LBB30588:
	vldr.32	s14, [r9, #20]
	vldr.32	s15, [r9, #32]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17524
	vldr.32	s14, [r9, #24]
	vldr.32	s15, [r9, #28]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17524
	vldr.32	s14, [r9, #36]
	vldr.32	s15, [r9, #40]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17524
	vldr.32	s14, [r9, #44]
	vldr.32	s15, [r9, #48]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17524
.LVL18141:
.LBE30588:
.LBE30587:
.LBB30589:
	vldr.32	s14, [sp, #64]
	vldr.32	s15, [sp, #52]
	vldr.32	s13, [sp, #76]
	vldr.32	s0, [sp, #48]
	vsub.f32	s20, s13, s14
	vsub.f32	s19, s15, s0
.LVL18142:
	vstr.32	s14, [sp, #12]	@ int
	bl	roundf
.LVL18143:
	vstr.32	s0, [sp, #20]	@ int
.LVL18144:
	vldr.32	s0, [sp, #12]
	bl	roundf
.LVL18145:
	vstr.32	s0, [sp, #16]	@ int
.LVL18146:
	vmov.f32	s0, s19
	bl	roundf
.LVL18147:
	vmov.f32	s15, s0
	vsub.f32	s13, s19, s15
	vldr.32	s21, .L17627+16
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s15, s19
	vmov.f32	s0, s20
	vstr.32	s15, [sp, #12]	@ int
.LVL18148:
	bl	roundf
.LVL18149:
	vsub.f32	s13, s20, s0
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s12, [sp, #20]	@ int
	vldr.32	s14, [sp, #16]	@ int
	vldr.32	s15, [sp, #12]	@ int
	vmovle.f32	s0, s20
.LVL18150:
	vadd.f32	s15, s12, s15
	vstr.32	s14, [sp, #68]
	vstr.32	s14, [sp, #64]
	vadd.f32	s14, s14, s0
	vstr.32	s12, [sp, #60]
	b	.L17628
.L17629:
	.align	2
.L17627:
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
.L17628:
	vstr.32	s12, [sp, #48]
	vstr.32	s15, [sp, #56]
	vstr.32	s15, [sp, #52]
	vstr.32	s14, [sp, #76]
	vstr.32	s14, [sp, #72]
.LVL18151:
.L17524:
.LBE30589:
	ldr	r1, [r9]
	cmp	r1, #-2147483648
	beq	.L17621
.LVL18152:
.LBB30590:
.LBI30590:
.LBB30591:
.LBE30591:
.LBE30590:
	ldr	r3, .L17627+20
.LBB30593:
.LBB30592:
	sub	r0, r1, #-2147483647
.LBE30592:
.LBE30593:
	cmp	r0, r3
	bls	.L17622
	cmp	r1, #0
	blt	.L17530
	add	r0, r6, #728
	bl	CtrTextures_acquire
.LVL18153:
	mov	r1, r0
.LVL18154:
.L17531:
	cmp	r1, #0
	beq	.L17528
	vldr.32	s15, [sp, #48]
	vldr.32	s14, [sp, #52]
	vsub.f32	s14, s14, s15
	vldr.32	s2, [r9, #12]
	vcmp.f32	s14, #0
	vldr.32	s0, [r9, #4]
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s15, s2, s0
	vdivne.f32	s15, s15, s14
.LVL18155:
	vldr.32	s14, .L17627+24
	vabs.f32	s15, s15
.LVL18156:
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
.LVL18157:
	cmp	r0, r3
	beq	.L17533
	mov	r0, r6
	str	r1, [sp, #12]
	str	r3, [sp, #16]
	bl	flushBatch
.LVL18158:
	ldr	r2, [sp, #8]
	ldr	r3, [sp, #16]
	ldr	r1, [sp, #12]
	strb	r3, [r2, #3416]
	vldr.32	s0, [r9, #4]
	vldr.32	s2, [r9, #12]
.LVL18159:
.L17533:
	add	r2, r9, #52
	vldr.32	s3, [r9, #16]
	vldr.32	s1, [r9, #8]
	mov	r3, r8
	str	r2, [sp]
	mov	r0, r6
	mov	r2, r7
	bl	emitPageTiles
.LVL18160:
.L17528:
.LBE30585:
	add	fp, fp, #1
.LVL18161:
	cmp	r4, fp
	add	r10, r10, #72
	bne	.L17534
.LBE30600:
	ldr	r3, [sp, #32]
	ldr	r2, [sp, #36]
	mov	r0, r6
	str	r3, [sp, #16]
	str	r2, [sp, #12]
	bl	flushBatch
.LVL18162:
	mov	r1, #0
	ldr	r3, [sp, #8]
	ldr	r2, [sp, #24]
	strb	r1, [r3, #3416]
	ldr	r3, [sp, #16]
	strb	r2, [r3, #1616]
	ldr	r3, [sp, #28]
	ldr	r2, [sp, #12]
	strb	r3, [r2, #1464]
.LBE30614:
.LBE30620:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
.LVL18163:
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL18164:
.L17501:
.LBB30621:
.LBB30615:
	ldr	r2, [r5, #3500]
	cmp	r2, #60
	addle	r2, r2, #1
	strle	r2, [r5, #3500]
	ldrb	r2, [r5, #3480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17506
	ldrb	r2, [r5, #469]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17507
	add	r0, r6, #15232
	ldr	r1, [r6, #112]
	add	r0, r0, #32
	bl	CtrDlglinger_noHold
.LVL18165:
	cmp	r0, #0
	beq	.L17617
	ldr	r3, [r5, #3484]
	sub	r3, r3, #1
	cmp	r3, #0
	str	r3, [r5, #3484]
	ldrgt	r3, [r5, #3496]
	addgt	r3, r3, #1
	strgt	r3, [r5, #3496]
.LVL18166:
	bgt	.L17499
.LVL18167:
.L17617:
.LBB30601:
.LBB30602:
	ldr	r10, [r5, #440]
.L17507:
.LBE30602:
.LBE30601:
.LVL18168:
.LBB30610:
.LBI30601:
.LBB30609:
	mov	r3, #0
.LBB30603:
.LBB30604:
	mov	r2, #255
.LBE30604:
.LBE30603:
	strb	r3, [r5, #3480]
	strb	r3, [r5, #2932]
	strb	r3, [r5, #2956]
.LVL18169:
.LBB30606:
.LBI30603:
.LBB30605:
	mov	r1, #3
	add	r0, r10, #8
	bl	C3D_FrameBufClear
.LVL18170:
.LBE30605:
.LBE30606:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	sub	r3, r3, #1
	cmp	r3, #1
	bhi	.L17510
.LVL18171:
.LBB30607:
.LBI30607:
.LBB30608:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L17510
.LVL18172:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18173:
.L17510:
.LBE30608:
.LBE30607:
	mov	r0, r6
	bl	applyBottomBacklight
.LVL18174:
.LBE30609:
.LBE30610:
.L17506:
.LBE30615:
.LBE30621:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L17499
.LBB30622:
.LBB30623:
	ldrb	r3, [r5, #2501]	@ zero_extendqisi2
.LBE30623:
.LBE30622:
	ldrb	r8, [r5, #2932]	@ zero_extendqisi2
.LVL18175:
.LBB30632:
.LBI30622:
.LBB30624:
	cmp	r3, #0
	beq	.L17623
	ldrb	r3, [r5, #2520]	@ zero_extendqisi2
.LBE30624:
.LBE30632:
	ldr	r7, [r9, #4]
.LBB30633:
.LBB30625:
	cmp	r3, #0
	add	r3, r6, #14784
.LBE30625:
.LBE30633:
	ldr	r4, [r9, #8]
.LBB30634:
.LBB30626:
	add	fp, r3, #8
.LVL18176:
	bne	.L17624
	cmp	r8, #0
	beq	.L17540
	add	r2, r6, #20480
	ldr	r2, [r2, #348]
	ldr	r1, [r5, #2952]
	sub	r2, r2, r1
	cmp	r2, #600
	bcc	.L17541
.L17540:
	vldr.32	s16, [r3, #8]
.LVL18177:
.L17539:
	vldr.32	s14, .L17627+28
	vldr.32	s11, [fp, #12]
	vldr.32	s17, [fp, #8]
	vldr.32	s15, .L17627+32
	vsub.f32	s13, s14, s16
	vldr.32	s12, [fp, #4]
	vadd.f32	s17, s17, s14
	vadd.f32	s15, s11, s15
	vadd.f32	s13, s13, s17
	vsub.f32	s15, s15, s12
	vldr.32	s1, .L17627+48
	vldr.32	s0, .L17627+44
	vsub.f32	s10, s12, s14
	vdiv.f32	s0, s0, s13
	vdiv.f32	s1, s1, s15
	vsub.f32	s16, s16, s14
.LVL18178:
	vstr.32	s10, [sp, #12]	@ int
.LVL18179:
	vadd.f32	s18, s11, s14
.LVL18180:
	bl	fminf
.LVL18181:
	vldr.32	s14, .L17627+36
.LVL18182:
	vcmpe.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s10, [sp, #12]	@ int
	bgt	.L17542
	vldr.32	s14, .L17627+40
	vcmpe.f32	s14, s0
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s14, s0
.L17542:
.LVL18183:
	cmp	r8, #0
	beq	.L17618
.LVL18184:
	add	r3, r5, #2928
	vldr.32	s15, [r3, #12]
	vcmpe.f32	s17, s15
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17618
	add	r10, r6, #15232
	vldr.32	s6, .L17627+44
	vldr.32	s7, [r10, #4]
	vdiv.f32	s12, s6, s7
	vadd.f32	s9, s12, s15
	vcmpe.f32	s16, s9
	vmrs	APSR_nzcv, FPSCR
	bgt	.L17543
	vldr.32	s13, [r10]
	vcmpe.f32	s18, s13
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17543
	vldr.32	s5, .L17627+48
	vdiv.f32	s11, s5, s7
	vadd.f32	s8, s11, s13
	vcmpe.f32	s10, s8
	vmrs	APSR_nzcv, FPSCR
	bgt	.L17543
.LVL18185:
	vcmpe.f32	s7, s14
	vmrs	APSR_nzcv, FPSCR
	ble	.L17545
	vdiv.f32	s12, s6, s14
	vdiv.f32	s11, s5, s14
	vstr.32	s14, [r10, #4]
.LVL18186:
	vadd.f32	s9, s15, s12
	vadd.f32	s8, s13, s11
.LVL18187:
.L17545:
	vcmpe.f32	s17, s9
	mov	r3, #45
	vmrs	APSR_nzcv, FPSCR
	str	r3, [r5, #2936]
.LVL18188:
	vsubgt.f32	s15, s17, s12
	addgt	r3, r5, #2928
	vstrgt.32	s15, [r3, #12]
.L17546:
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	addmi	r3, r5, #2928
	vmovmi.f32	s15, s16
	vstrmi.32	s16, [r3, #12]
.L17548:
	vcmpe.f32	s18, s8
	vmrs	APSR_nzcv, FPSCR
	vsubgt.f32	s13, s18, s11
	vstrgt.32	s13, [r10]
.LVL18189:
.L17550:
	vcmpe.f32	s10, s13
	vmrs	APSR_nzcv, FPSCR
	vstrmi.32	s10, [r10]
	vmovmi.f32	s13, s10
.L17552:
	vmov	s14, r7	@ int
.LVL18190:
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
.LVL18191:
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17566
	bl	floorf
.LVL18192:
	vmov.f32	s17, s0
.LVL18193:
.L17554:
	vcmpe.f32	s16, #0
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17567
	vmov.f32	s0, s16
	bl	floorf
.LVL18194:
.L17555:
.LBE30626:
.LBE30634:
.LBB30635:
.LBB30636:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
.LBE30636:
.LBE30635:
.LBB30639:
.LBB30627:
	add	r3, r5, #2928
	vstr.32	s17, [r3, #12]
	vstr.32	s0, [r10]
.LBE30627:
.LBE30639:
.LVL18195:
.LBB30640:
.LBI30635:
.LBB30637:
	beq	.L17557
.LVL18196:
.L17556:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18197:
.L17557:
.LBE30637:
.LBE30640:
	mov	r3, #0
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	cmp	r1, #0
	orrle	r8, r8, #1
.LVL18198:
	cmp	r8, #0
	beq	.L17499
.L17561:
	mov	r3, #1
	add	r2, r6, #15232
	lsl	r3, r3, r1
	vldr.32	s14, [r2, #4]
	vldr.32	s13, .L17630
	vmov	s15, r3	@ int
	vcmpe.f32	s14, s13
	vcvt.f32.s32	s15, s15
.LVL18199:
	add	r5, r5, #2928
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s14, s15, s14
.LVL18200:
	vldr.32	s0, [r5, #12]
	vldr.32	s5, .L17630+4
	vldr.32	s1, [r2]
	vldr.32	s3, .L17630+8
	vldr.32	s2, .L17630+12
	ldr	r2, .L17630+28
.LVL18201:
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
.LVL18202:
	b	.L17499
.LVL18203:
.L17515:
.LBB30641:
.LBB30616:
	vsub.f32	s10, s10, s8
	vldr.32	s15, .L17630+12
	vldr.32	s13, .L17630+16
	vmla.f32	s15, s10, s16
	vnmls.f32	s14, s15, s13
	vmov.f32	s0, s14
.LVL18204:
	bl	floorf
.LVL18205:
	vmov.f32	s17, s0
.LVL18206:
	b	.L17516
.LVL18207:
.L17622:
.LBB30611:
.LBB30599:
.LBB30594:
	ldr	r3, .L17630+32
	ldrb	r3, [r3, #913]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L17528
	mov	r3, #1
	ldr	r2, .L17630+32
	ldr	r0, .L17630+36
	strb	r3, [r2, #913]
	bl	logWarn
.LVL18208:
	b	.L17528
.L17530:
.LBE30594:
	sxth	r1, r1
	mov	r0, r6
	bl	surfaceSpritePage
.LVL18209:
	mov	r1, r0
	b	.L17531
.L17621:
.LVL18210:
.LBB30595:
.LBI30595:
.LBB30596:
	vldr.32	s3, .L17630+16
.LBE30596:
.LBE30595:
	add	r2, r9, #52
.LVL18211:
.LBB30598:
.LBB30597:
	add	r1, r6, #15808
	str	r2, [sp]
	mov	r3, r8
	mov	r2, r7
.LVL18212:
	mov	r0, r6
	vmov.f32	s2, s3
	vmov.f32	s1, s3
	vmov.f32	s0, s3
	add	r1, r1, #56
	bl	emitQuad
.LVL18213:
.LBE30597:
.LBE30598:
	b	.L17528
.LVL18214:
.L17620:
.LBE30599:
.LBE30611:
	add	r9, r5, #3488
	vldr.32	s14, [r9]
	vadd.f32	s13, s14, s19
	vcmpe.f32	s13, s15
	vmrs	APSR_nzcv, FPSCR
	ble	.L17625
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L17630+16
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL18215:
	vstr.32	s0, [r9]
	vsub.f32	s18, s0, s18
.LVL18216:
	b	.L17560
.LVL18217:
.L17612:
	vldr.32	s16, .L17630+16
	b	.L17511
.LVL18218:
.L17624:
.LBE30616:
.LBE30641:
.LBB30642:
.LBB30628:
	add	fp, r3, #28
.LVL18219:
	add	r3, r6, #20480
	ldr	r3, [r3, #348]
	str	r3, [r5, #2952]
	add	r3, r5, #2512
	vldr.32	s16, [r3, #12]
	b	.L17539
.LVL18220:
.L17625:
.LBE30628:
.LBE30642:
.LBB30643:
.LBB30617:
	vsub.f32	s18, s14, s0
.LVL18221:
	b	.L17560
.LVL18222:
.L17618:
	add	r10, r6, #15232
.L17543:
.LVL18223:
.LBE30617:
.LBE30643:
.LBB30644:
.LBB30629:
	mov	r3, #1
	vldr.32	s11, .L17630+12
	vldr.32	s15, .L17630+8
	strb	r3, [r5, #2932]
	vstr.32	s14, [r10, #4]
	vldr.32	s13, .L17630+20
	vdiv.f32	s12, s11, s14
	vdiv.f32	s11, s15, s14
	vldr.32	s15, [fp]
	vsub.f32	s15, s15, s13
	add	r3, r5, #2928
	vstr.32	s15, [r3, #12]
	vldr.32	s8, .L17630+24
	vldr.32	s13, [fp, #4]
	vsub.f32	s13, s13, s8
	vadd.f32	s9, s15, s12
	vstr.32	s13, [r10]
	vadd.f32	s8, s13, s11
	b	.L17545
.LVL18224:
.L17623:
	cmp	r8, #0
	beq	.L17536
	ldr	r2, [r5, #2936]
	sub	r2, r2, #1
	cmp	r2, #0
	str	r2, [r5, #2936]
.LVL18225:
	strble	r3, [r5, #2932]
	ble	.L17536
.L17537:
.LVL18226:
.LBE30629:
.LBE30644:
.LBB30645:
.LBB30638:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L17556
.LVL18227:
.LBE30638:
.LBE30645:
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	b	.L17561
.LVL18228:
.L17536:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
	cmp	r3, #1
	bls	.L17626
	ldr	r3, [r5, #2968]
	add	r3, r3, #1
	str	r3, [r5, #2968]
	b	.L17499
.LVL18229:
.L17567:
.LBB30646:
.LBB30630:
	vldr.32	s0, .L17630+4
	b	.L17555
.LVL18230:
.L17566:
	vldr.32	s17, .L17630+4
.LVL18231:
	b	.L17554
.LVL18232:
.L17626:
.LBE30630:
.LBE30646:
.LBB30647:
.LBI30647:
.LBB30648:
	add	r2, r6, #16384
	ldrb	r2, [r2, #3580]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17559
.LVL18233:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18234:
.LBE30648:
.LBE30647:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
.LVL18235:
.L17559:
	ldr	r2, [r5, #2964]
	add	r3, r3, #1
	add	r2, r2, #1
	strb	r3, [r5, #2956]
	str	r2, [r5, #2964]
	b	.L17499
.LVL18236:
.L17541:
.LBB30649:
.LBB30631:
	mov	r3, #45
	str	r3, [r5, #2936]
	b	.L17537
.L17631:
	.align	2
.L17630:
	.word	1065353216
	.word	0
	.word	1131413504
	.word	1134559232
	.word	1056964608
	.word	1113587712
	.word	1105199104
	.word	.LANCHOR4+1200
	.word	.LANCHOR24
	.word	.LC470
.LBE30631:
.LBE30649:
.LFE1053:
	.size	presentBottom, .-presentBottom
@@ new helper
emitQuad:
.LVL16759:
.LFB486:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL16760:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL16761:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L16789
.LVL16762:
.L16767:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L16769
	mov	r0, r5
.LVL16763:
	bl	transparentDrawIsNoop
.LVL16764:
	cmp	r0, #0
	bne	.L16766
.L16769:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L16770
	mov	r0, r5
	bl	recordingSurface
.LVL16765:
	cmp	r0, #0
	beq	.L16772
.LBB28585:
	ldr	r3, .L16794+12
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16790
.LVL16766:
.L16766:
.LBE28585:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL16767:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL16768:
.L16770:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL16769:
	cmp	r0, #0
	bne	.L16766
	mov	r0, r5
	bl	recordingSurface
.LVL16770:
	subs	r1, r0, #0
	beq	.L16772
	vldr.32	s3, .L16794
.LVL16771:
	mov	r3, r7
	mov	r0, r5
.LVL16772:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL16773:
	vmov.f32	s1, s3
.LVL16774:
	vmov.f32	s0, s3
.LVL16775:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL16776:
	b	.L16766
.LVL16777:
.L16772:
	vldr.32	s15, .L16794+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L16791
.L16773:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL16778:
	mov	r2, #6
	bl	reserveBatch
.LVL16779:
	subs	r3, r0, #0
	beq	.L16766
.LBB28586:
.LBI28586:
.LBB28587:
	ldr	r2, .L16794+16
	ldrb	r2, [r2]	@ zero_extendqisi2
.LBE28587:
.LBE28586:
	tst	r2, #1
	bne	.L16792
.LVL16780:
.L16774:
	add	r5, r5, #12288
.LVL16781:
	ldr	r2, [r5, #584]	@ float
.LVL16782:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL16783:
	ldr	r0, [r4]	@ unaligned
.LVL16784:
.LBB28588:
.LBI28588:
.LBB28589:
	vstr.32	s18, [r3, #12]
.LVL16785:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL16786:
.LBE28589:
.LBE28588:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL16787:
	ldr	lr, [r4, #4]	@ unaligned
.LVL16788:
.LBB28590:
.LBI28590:
.LBB28591:
	vstr.32	s19, [r3, #36]
.LVL16789:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL16790:
.LBE28591:
.LBE28590:
	ldr	ip, [r6, #8]	@ float
.LVL16791:
	ldr	lr, [r7, #8]	@ float
.LVL16792:
	ldr	r1, [r4, #8]	@ unaligned
.LVL16793:
.LBB28592:
.LBI28592:
.LBB28593:
	vstr.32	s19, [r3, #60]
.LVL16794:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE28593:
.LBE28592:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL16795:
.LBB28595:
.LBB28594:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL16796:
.LBE28594:
.LBE28595:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L16793
	ldr	lr, [r6]	@ float
.LVL16797:
	ldr	r4, [r7]	@ float
.LVL16798:
.LBB28596:
.LBI28596:
.LBB28597:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL16799:
.LBE28597:
.LBE28596:
	ldr	r0, [r6, #8]	@ float
.LVL16800:
	ldr	lr, [r7, #8]	@ float
.LVL16801:
.LBB28598:
.LBI28598:
.LBB28599:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL16802:
.LBE28599:
.LBE28598:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL16803:
.LBB28600:
.LBI28600:
.LBB28601:
	vstr.32	s18, [r3, #132]
.LVL16804:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL16805:
.LBE28601:
.LBE28600:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL16806:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL16807:
.L16789:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L16767
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L16767
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL16808:
	cmp	r1, #0
	bne	.L16767
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL16809:
	b	.L16766
.LVL16810:
.L16791:
	vldr.32	s15, .L16794+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L16773
.LVL16811:
.L16793:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL16812:
.LBB28602:
.LBI28602:
.LBB28603:
	vstr.32	s18, [r3, #84]
.LVL16813:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL16814:
.LBE28603:
.LBE28602:
	b	.L16766
.LVL16815:
.L16792:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL16816:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL16817:
	ldr	r3, [sp, #12]
	b	.L16774
.LVL16818:
.L16790:
.LBB28604:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L16794+20
.LVL16819:
	strb	r2, [r3]
.LBE28604:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL16820:
.LBB28605:
	b	logWarn
.LVL16821:
.L16795:
	.align	2
.L16794:
	.word	0
	.word	981467136
	.word	1065353216
	.word	logged_.91
	.word	shopTrace
	.word	.LC466
.LBE28605:
.LFE486:
	.size	emitQuad, .-emitQuad
flushBatch:
.LVL9741:
.LFB442:
	@ args = 0, pretend = 0, frame = 368
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11}
	add	fp, r0, #12288
	ldr	r3, [fp, #3608]
	sub	sp, sp, #436
	str	r3, [sp, #104]
	ldrb	r3, [fp, #3832]	@ zero_extendqisi2
	mov	r10, r0
	cmp	r3, #0
	ldr	r5, [fp, #3604]
	ldr	r7, [fp, #3644]
	bne	.L10214
.LVL9742:
.L9852:
	ldr	r3, [sp, #104]
	subs	r3, r5, r3
.LVL9743:
	str	r3, [sp, #64]
	beq	.L9882
	cmp	r7, #0
	beq	.L9882
	add	r2, r10, #28672
	ldrb	r3, [r2, #936]	@ zero_extendqisi2
.LVL9744:
	str	r2, [sp, #100]
	cmp	r3, #0
	beq	.L9885
	add	r8, r10, #20480
	ldr	r2, [r2, #932]
	ldr	r3, [r8, #348]
	cmp	r2, r3
	beq	.L10215
.L9885:
	ldr	r3, .L10249+12
	ldr	r3, [r3]
	cmp	r3, #0
	beq	.L9921
	ldr	r4, .L10249+16
	ldr	r5, .L10249+20
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	add	r9, r10, #16384
	bls	.L9922
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9923
.L9921:
.LBB19692:
	ldr	r3, .L10249+24
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10216
.L9924:
.LBE19692:
.LBB19693:
.LBB19694:
	mov	r2, #0
	mov	r3, #1
.LBE19694:
.LBE19693:
	ldr	r1, [fp, #3604]
.LBB19697:
.LBB19695:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
.LBE19695:
.LBE19697:
	str	r1, [fp, #3608]
.LVL9745:
.LBB19698:
.LBI19693:
.LBB19696:
	ldr	r1, [fp, #3644]
	cmp	r0, r2
	str	r1, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
.LBE19696:
.LBE19698:
.LBB19699:
.LBB19700:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
.LVL9746:
.L9851:
.LBE19700:
.LBE19699:
	add	sp, sp, #436
	@ sp needed
	vldm	sp!, {d8-d11}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL9747:
.L9923:
.LBB19704:
.LBI19704:
.LBB19705:
.LBB19706:
.LBI19706:
.LBB19707:
	add	r3, r10, #20480
	ldr	r1, [r3, #356]
	ldr	r2, [r3, #348]
	cmp	r1, r2
.LVL9748:
	ldreq	r6, [r3, #352]
	movne	r6, #9
	addeq	r6, r6, #9
	bl	CtrGpu_queueCapacity
.LVL9749:
.LBE19707:
.LBE19706:
	cmp	r0, r6
	bcs	.L10217
.L9927:
.LBB19708:
	ldr	r3, .L10249+28
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10218
.L9931:
.LBE19708:
.LVL9750:
.LBB19709:
.LBI19709:
.LBB19710:
	mov	r0, r10
	add	r1, sp, #272
	bl	endFrameEarly
.LVL9751:
	mov	r0, r10
	add	r1, sp, #272
	bl	resumeFrame
.LVL9752:
.L9922:
.LBE19710:
.LBE19709:
.LBE19705:
.LBE19704:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	CtrDrawpath_batch
.LVL9753:
	cmp	r0, #0
	bne	.L9932
	ldr	r3, [sp, #100]
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10219
	add	r8, r10, #20480
	ldrb	r3, [r8, #2320]	@ zero_extendqisi2
	sub	r2, r3, #1
	cmp	r3, #4
	cmpne	r2, #1
	bls	.L10220
	mov	r0, r10
	bl	prophecyBatches
.LVL9754:
	cmp	r0, #0
	bne	.L10221
	ldrb	r3, [r8, #1639]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10222
	ldrb	r3, [r8, #2160]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10223
	ldrb	r4, [r8, #2280]	@ zero_extendqisi2
	cmp	r4, #0
	bne	.L10224
	ldrb	r5, [r8, #2401]	@ zero_extendqisi2
	cmp	r5, #0
	bne	.L10225
	ldr	r3, [fp, #3660]
	cmp	r3, #1
	bhi	.L10226
	ldr	r3, [sp, #100]
.LBB19720:
.LBB19721:
	ldr	r7, [fp, #3644]
.LBE19721:
.LBE19720:
	ldr	r3, [r3, #564]
	str	r3, [sp, #72]
	cmp	r3, #0
.LBB19995:
.LBB19996:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBE19996:
.LBE19995:
	beq	.L9992
.LVL9755:
.LBB20172:
.LBI20172:
.LBB20173:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB20174:
.LBB20175:
	ldr	r2, [r7, #12]
.LBE20175:
.LBE20174:
	lsrne	r3, r3, #5
.LVL9756:
.LBB20178:
.LBI20174:
.LBB20176:
	rsb	r3, r3, #0
.LVL9757:
	and	r3, r3, #6
.LVL9758:
	bic	r2, r2, #6
	orr	r2, r2, r3
.LBE20176:
.LBE20178:
.LBB20179:
.LBB20180:
	ldr	r1, [sp, #72]
.LBE20180:
.LBE20179:
.LBB20182:
.LBB20177:
	str	r2, [r7, #12]
.LVL9759:
.LBE20177:
.LBE20182:
.LBB20183:
.LBI20179:
.LBB20181:
	ldr	r2, [r1, #12]
	add	r4, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	add	r6, r10, #16000
	str	r5, [sp, #80]
	add	r5, r10, #16064
	str	r4, [sp, #68]
	str	r4, [sp, #76]
	str	r3, [r1, #12]
.LVL9760:
.LBE20181:
.LBE20183:
.LBB20184:
	add	r6, r6, #60
	add	r5, r5, #12
.LVL9761:
.L9995:
	mov	ip, r4
	ldr	lr, [r6, #4]!
	add	r4, r4, #20
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
	cmp	r6, r5
	str	r3, [ip]
	bne	.L9995
.LBE20184:
.LBB20185:
.LBB20186:
	mov	r3, #0
	str	r3, [sp, #288]
	mov	r3, #512
.LBE20186:
.LBE20185:
	add	r4, r10, #24576
.LBB20190:
.LBB20187:
	str	r3, [sp, #276]
.LBE20187:
.LBE20190:
	ldrb	r3, [r4, #1464]	@ zero_extendqisi2
.LBB20191:
.LBB20192:
	mov	r2, #4
.LBE20192:
.LBE20191:
	cmp	r3, #2
.LBB20195:
.LBB20196:
	ldr	r3, .L10249+32
	add	r1, sp, #272
	strh	r3, [r1]	@ movhi
.LBE20196:
.LBE20195:
.LBB20198:
.LBB20199:
	movne	r3, #3
.LBE20199:
.LBE20198:
.LBB20200:
.LBB20201:
	addeq	r1, sp, #280
	addeq	r1, r1, #2
.LBE20201:
.LBE20200:
.LBB20204:
.LBB20193:
	str	r2, [sp, #280]
.LBE20193:
.LBE20204:
.LBB20205:
.LBB20202:
	strheq	r2, [r1]	@ movhi
	add	r2, sp, #272
	strh	r3, [r2, #2]	@ movhi
.LBE20202:
.LBE20205:
.LBB20206:
.LBB20207:
	ldrb	r3, [r4, #1477]	@ zero_extendqisi2
	add	r2, r2, #2
	cmp	r3, #0
.LBE20207:
.LBE20206:
.LBB20232:
.LBB20188:
	ldr	r5, [sp, #80]
.LBE20188:
.LBE20232:
.LVL9762:
.LBB20233:
.LBI20185:
.LBB20189:
.LBE20189:
.LBE20233:
.LBB20234:
.LBI20195:
.LBB20197:
.LBE20197:
.LBE20234:
.LBB20235:
.LBI20191:
.LBB20194:
.LBE20194:
.LBE20235:
.LBB20236:
.LBI20236:
.LBB20237:
.LBE20237:
.LBE20236:
.LBB20238:
.LBI20200:
.LBB20203:
.LBE20203:
.LBE20238:
.LBB20239:
.LBI20206:
.LBB20230:
	beq	.L9997
	mov	r0, r10
	bl	palWeightNow
.LVL9763:
	mov	r3, #0
	ldr	r1, [r4, #1468]
	add	r2, r4, #1472
	cmp	r1, #255
	vstr.32	s0, [r2, #8]
	vmov.f32	s15, s0
	strb	r3, [r4, #1477]
	bhi	.L9997
.LBB20208:
.LVL9764:
.LBB20209:
.LBI20209:
.LBB20210:
	vcmp.f32	s0, #0
.LBE20210:
.LBE20209:
	mov	r3, #12
.LBB20224:
.LBB20219:
	vmrs	APSR_nzcv, FPSCR
.LBE20219:
.LBE20224:
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldrb	r3, [r3, #204]	@ zero_extendqisi2
.LBB20225:
.LBB20220:
	bls	.L10199
.LVL9765:
.LBB20211:
.LBI20211:
.LBB20212:
	vldr.32	s14, .L10249
	vcmp.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10200
	vldr.32	s13, .L10249+4
	vldr.32	s14, .L10249+8
	vmla.f32	s14, s0, s13
	vcvt.u32.f32	s14, s14
	vstr.32	s14, [sp, #80]	@ int
	ldrb	r5, [sp, #80]	@ zero_extendqisi2
.LVL9766:
.LBE20212:
.LBE20211:
.LBE20220:
.LBE20225:
	cmp	r5, r3
	beq	.L10002
.LVL9767:
.L10030:
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldr	r0, [r3, #208]
	ldr	r2, [r8, #348]
	add	r0, r0, #30
	cmp	r0, r2
	addhi	r0, r2, #60
	strhi	r0, [r3, #212]
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	str	r2, [r3, #208]
	strb	r5, [r3, #204]
.L9997:
.LBE20208:
	add	r4, r4, #1472
	vldr.32	s15, [r4, #8]
.LVL9768:
.LBE20230:
.LBE20239:
.LBB20240:
.LBI20240:
.LBB20241:
	vcmp.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	bls	.L10004
.LVL9769:
.LBB20242:
.LBI20242:
.LBB20243:
	vldr.32	s14, .L10249
	vcmp.f32	s15, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10006
.LVL9770:
.L10002:
	vldr.32	s13, .L10249+4
	vldr.32	s14, .L10249+8
	vmla.f32	s14, s15, s13
.LBE20243:
.LBE20242:
.LBE20241:
.LBE20240:
	vcvt.u32.f32	s15, s14
.LVL9771:
	vmov	r3, s15	@ int
	lsl	r3, r3, #24
.LVL9772:
.L10031:
.LBB20244:
.LBI20244:
.LBB20245:
.LBE20245:
.LBE20244:
	ldr	r8, [sp, #68]
	add	r6, sp, #292
.LBB20247:
.LBB20246:
	str	r3, [sp, #284]
.LVL9773:
.LBE20246:
.LBE20247:
	ldmia	r8!, {r0, r1, r2, r3}
	stmia	r6!, {r0, r1, r2, r3}
	ldr	r3, [r8]
	add	r4, sp, #312
	str	r3, [r6]
.LVL9774:
.LBB20248:
.LBI20248:
.LBB20249:
	ldr	r3, .L10249+120
.LBE20249:
.LBE20248:
	add	r5, sp, #172
.LBB20251:
.LBB20250:
	str	r3, [sp, #292]
.LVL9775:
.LBE20250:
.LBE20251:
	ldmia	r5!, {r0, r1, r2, r3}
	stmia	r4!, {r0, r1, r2, r3}
	ldr	r3, [r5]
	add	ip, sp, #332
	add	lr, sp, #192
	str	r3, [r4]
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
.LBB20252:
.LBB20253:
.LBB20254:
.LBB20255:
	mov	r4, #1
.LBE20255:
.LBE20254:
.LBE20253:
.LBE20252:
	str	r3, [ip]
	ldr	r5, [sp, #100]
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL9776:
	mov	r3, r5
	ldr	lr, [r3, #580]	@ float
.LVL9777:
	add	r3, r3, #540
	ldrsb	r3, [r3]
.LVL9778:
.LBB20263:
.LBB20260:
	ldr	r2, .L10249+140
.LBB20258:
.LBB20256:
	ldr	ip, .L10249+136
.LBE20256:
.LBE20258:
.LBE20260:
.LBE20263:
	mov	r1, r7
	ldr	r6, [r5, #572]	@ float
	ldr	r7, [r5, #568]	@ float
.LVL9779:
	ldr	r5, [r5, #576]	@ float
.LVL9780:
.LBB20264:
.LBI20252:
.LBB20261:
.LBB20259:
.LBI20254:
.LBB20257:
	strb	r4, [ip, r3]
.LVL9781:
.LBE20257:
.LBE20259:
.LBE20261:
.LBE20264:
	mov	r0, #0
.LBB20265:
.LBB20262:
	add	r3, r2, r3, lsl #4
.LVL9782:
	str	r5, [r3, #4]	@ float
	str	r7, [r3, #12]	@ float
	str	r6, [r3, #8]	@ float
	str	lr, [r3]	@ float
.LVL9783:
.LBE20262:
.LBE20265:
	bl	C3D_TexBind
.LVL9784:
	mov	r0, r4
	ldr	r1, [sp, #72]
	bl	C3D_TexBind
.LVL9785:
.LBB20266:
	mov	r4, #0
	add	r5, sp, #272
.LVL9786:
.L10008:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9787:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9788:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL9789:
	bne	.L10008
.LBE20266:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10009
.LVL9790:
.LBB20267:
.LBI20267:
.LBB20268:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10009
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10227
.LVL9791:
.L10009:
.LBE20268:
.LBE20267:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL9792:
.L10010:
.LBB20269:
	mov	r4, #0
.LVL9793:
	ldr	r5, [sp, #76]
.LVL9794:
.L10011:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9795:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9796:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL9797:
	bne	.L10011
.LVL9798:
.L10212:
.LBE20269:
	mov	r4, #0
	ldr	r3, .L10249+72
	ldr	r0, [fp, #3768]
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
	bl	C3D_BindProgram
.LVL9799:
	strb	r4, [r9, #3209]
.L9932:
.LBE20173:
.LBE20172:
	mov	r2, #1
	ldr	r3, [r9, #3512]
	strb	r2, [r9, #3540]
	cmp	r3, #0
	ldrge	r1, [r9, #3420]
	addge	r3, r3, r3, lsl #5
	addge	r3, r1, r3, lsl #3
	strb	r2, [r9, #3552]
	strbge	r2, [r3, #41]
.LBB20272:
.LBB20273:
	mov	r2, #1
	mov	r1, #0
.LBE20273:
.LBE20272:
	ldr	r3, [fp, #3604]
	ldr	r0, [sp, #100]
	str	r3, [fp, #3608]
	ldr	r3, [r0, #784]
	add	r3, r3, r2
	str	r3, [r0, #784]
.LVL9800:
.LBB20275:
.LBI20272:
.LBB20274:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
	ldr	r3, [fp, #3644]
	cmp	r0, r1
	str	r3, [fp, #3648]
	str	r2, [fp, #3660]
	strb	r2, [fp, #3664]
	strb	r1, [fp, #3772]
.LBE20274:
.LBE20275:
.LBB20276:
.LBB19701:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L9851
.LVL9801:
.L9882:
.LBE19701:
.LBE20276:
.LBB20277:
.LBB19702:
	mov	r2, #0
	mov	r3, #1
.LVL9802:
	ldrb	r1, [fp, #3630]	@ zero_extendqisi2
.LBE19702:
.LBE20277:
	str	r5, [fp, #3608]
.LVL9803:
.LBB20278:
.LBI19699:
.LBB19703:
	cmp	r1, r2
	str	r7, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L9851
.LVL9804:
.L10214:
.LBE19703:
.LBE20278:
.LBB20279:
.LBI20279:
.LBB20280:
	mov	ip, #0
	add	r2, fp, #3616
	strb	ip, [fp, #3832]
.LVL9805:
	ldrh	r2, [r2, #13]	@ unaligned
	add	r1, r0, #15936
	str	r2, [sp, #128]
	mov	r2, r1
	add	lr, r0, #28672
	ldr	r0, [fp, #3660]
.LVL9806:
	ldr	r2, [r2, #8]	@ unaligned
	str	r0, [sp, #108]
.LVL9807:
	ldrb	r0, [fp, #3664]	@ zero_extendqisi2
	str	r1, [sp, #116]
	str	r0, [sp, #120]
	ldrb	r0, [fp, #3772]	@ zero_extendqisi2
	add	r3, sp, #272
	str	r0, [sp, #124]
	ldr	r0, [r1]	@ unaligned
	ldr	r1, [r1, #4]	@ unaligned
	ldr	r4, [fp, #3836]
	ldr	r6, [fp, #3840]
	str	r3, [sp, #132]
	stmia	r3!, {r0, r1, r2}
.LVL9808:
	ldr	r3, [lr, #564]
	cmp	r4, #1
	str	lr, [sp, #100]
	str	r6, [sp, #96]
	str	r3, [sp, #112]
.LVL9809:
	bls	.L9853
.LBB20281:
.LVL9810:
	cmp	r6, ip
	beq	.L9855
	add	r8, r10, #16192
	add	r8, r8, #8
.LVL9811:
	str	r7, [sp, #80]
.LBB20282:
.LBB20283:
	mov	r6, ip
	mov	r7, r8
	mov	r9, r5
	add	r3, r10, #19200
.LVL9812:
	str	r3, [sp, #88]
	ldrb	r2, [r8, #16]	@ zero_extendqisi2
.LBB20284:
.LBB20285:
	add	r3, r10, #16384
.LBE20285:
.LBE20284:
.LBE20283:
.LBE20282:
	str	ip, [sp, #84]
.LBB20308:
.LBB20305:
.LBB20300:
.LBB20295:
	str	r3, [sp, #92]
	str	r4, [sp, #76]
.LVL9813:
.L9856:
.LBE20295:
.LBE20300:
	cmp	r2, r6
	bls	.L10228
.L9873:
	ldr	r0, [r8, #4]!
.LVL9814:
.LBB20301:
.LBI20284:
.LBB20296:
	ldrb	r1, [r0, #4]	@ zero_extendqisi2
	and	r1, r1, #15
.LVL9815:
	add	r3, r1, #15
	and	r3, r3, #15
	cmp	r3, #2
	bls	.L10210
	cmp	r1, #12
	beq	.L10210
	ands	r3, r1, #11
	bne	.L10206
	ldr	r5, [r0]
	cmp	r5, #0
	beq	.L10206
.LBE20296:
.LBE20301:
	ldr	ip, [fp, #3852]
.LBB20302:
.LBB20297:
	ldr	lr, [ip, #20]
	ldr	r2, [ip, #24]
	mul	lr, r2, lr
.LVL9816:
.LBB20286:
	cmp	lr, #0
	ble	.L10206
	ldr	r2, [ip, #28]
	b	.L9862
.L10250:
	.align	2
.L10249:
	.word	1065353216
	.word	1132396544
	.word	1056964608
	.word	gpuCmdBuf
	.word	gpuCmdBufOffset
	.word	gpuCmdBufSize
	.word	logged_.113
	.word	logged_.109
	.word	3651
	.word	-1030792151
	.word	logged_.110
	.word	.LC298
	.word	.LC306
	.word	.LC302
	.word	logged_.111
	.word	.LC297
	.word	921140
	.word	3892
	.word	__C3D_Context
	.word	921155
	.word	983295
	.word	-8355712
	.word	.LC293
	.word	.LC300
	.word	.LC305
	.word	.LC291
	.word	.LC292
	.word	.LC299
	.word	.LC304
	.word	.LC307
	.word	983055
	.word	196611
	.word	6227188
	.word	65540
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	-831624408
	.word	1315859240
	.word	.LC96
	.word	.LC294
	.word	.LC295
	.word	.LC296
	.word	.LC301
	.word	65537
	.word	5505108
	.word	15663343
.LVL9817:
.L10229:
	add	r3, r3, #1
.LVL9818:
	cmp	lr, r3
	add	r2, r2, #60
	beq	.L10206
.LVL9819:
.L9862:
	cmp	r0, r2
	bne	.L10229
.LBE20286:
.LVL9820:
	ldr	r2, [r10, #736]
.LBB20287:
	mov	r4, #0
.LBE20287:
	sub	r2, ip, r2
	ldr	ip, .L10249+36
	asr	r2, r2, #2
	mul	r2, ip, r2
.LVL9821:
.LBB20290:
	ldrh	ip, [r0, #8]
	ldrh	lr, [r0, #10]
.LVL9822:
	str	ip, [sp, #64]
	ldr	ip, [sp, #88]
	str	r0, [sp, #68]
	add	ip, ip, #68
	str	r5, [sp, #72]
	b	.L9865
.LVL9823:
.L9863:
	add	r4, r4, #1
.LVL9824:
	cmp	r4, #16
	add	ip, ip, #20
	beq	.L10230
.LVL9825:
.L9865:
.LBB20288:
.LBE20288:
.LBB20289:
	ldr	r0, [ip]
	cmp	r2, r0
	bne	.L9863
	ldr	r0, [ip, #4]
	cmp	r0, r3
	bne	.L9863
	ldr	r0, [ip, #8]
	cmp	r0, r1
	bne	.L9863
	ldrh	r0, [ip, #12]
	cmp	r0, lr
	bne	.L9863
	ldrh	r0, [ip, #14]
	ldr	r5, [sp, #64]
	cmp	r0, r5
	bne	.L9863
.LVL9826:
	add	r3, r4, r4, lsl #2
.LVL9827:
	add	r3, r10, r3, lsl #2
	add	r3, r3, #19200
	ldrb	ip, [r3, #84]	@ zero_extendqisi2
	b	.L9864
.LVL9828:
.L10206:
.LBE20289:
.LBE20290:
.LBE20297:
.LBE20302:
.LBE20305:
.LBE20308:
.LBE20281:
.LBB20311:
	ldr	r3, .L10249+40
	mov	r5, r9
	ldrb	r2, [r3]	@ zero_extendqisi2
	ldr	r4, [sp, #76]
	cmp	r2, #0
	ldr	r7, [sp, #80]
.LBE20311:
.LBB20312:
	bne	.L9855
	mov	r2, #1
	mov	r1, r4
	ldr	r0, .L10249+44
	strb	r2, [r3]
	bl	logWarn
.LVL9829:
.LBE20312:
	ldr	r3, [fp, #3840]
.LBB20313:
	ldr	r4, [fp, #3836]
.LBE20313:
	str	r3, [sp, #96]
.L9853:
.LBB20314:
.LVL9830:
	cmp	r4, #0
	beq	.L9880
.LVL9831:
.L9855:
	mov	r4, #0
	ldr	r2, [sp, #96]
.L9881:
.LVL9832:
	mov	r1, #0
	mov	r0, r10
	bl	addHoldDraw
.LVL9833:
	ldr	r3, [fp, #3836]
	add	r4, r4, #1
.LVL9834:
	cmp	r4, r3
.LBE20314:
	ldr	r2, [fp, #3840]
.LBB20315:
	bcc	.L9881
	str	r2, [sp, #96]
.LVL9835:
.L9880:
.LBE20315:
	mov	r0, r10
	ldr	r1, [sp, #96]
	ldr	r2, [fp, #3844]
	bl	addHoldDraw
.LVL9836:
	mov	r2, #0
	str	r2, [fp, #3836]
	str	r2, [fp, #3840]
	str	r2, [fp, #3844]
	ldr	r2, [sp, #104]
	ldr	r1, [sp, #112]
	str	r2, [fp, #3608]
	ldr	r2, [sp, #100]
	ldr	r3, [sp, #132]
	str	r5, [fp, #3604]
	str	r7, [fp, #3644]
	str	r1, [r2, #564]
	ldmia	r3!, {r0, r1, r2}
	ldr	r3, [sp, #116]
	add	ip, fp, #3616
	str	r0, [r3]	@ unaligned
	str	r1, [r3, #4]	@ unaligned
	str	r2, [r3, #8]	@ unaligned
	ldr	r3, [sp, #108]
	str	r3, [fp, #3660]
	ldr	r3, [sp, #120]
	strb	r3, [fp, #3664]
	ldr	r3, [sp, #124]
	strb	r3, [fp, #3772]
	ldr	r3, [sp, #128]
	strh	r3, [ip, #13]	@ unaligned
.LVL9837:
	b	.L9852
.LVL9838:
.L10216:
.LBE20280:
.LBE20279:
.LBB20334:
	mov	r2, #1
	ldr	r0, .L10249+48
	strb	r2, [r3]
	bl	logWarn
.LVL9839:
	b	.L9924
.L10215:
.LBE20334:
.LBB20335:
.LBB20336:
	vldr.32	s13, .L10249+144
	vldr.32	s12, .L10249+148
	vmov.f32	s11, s13
	vmov.f32	s10, s12
	ldr	r3, [sp, #104]
	ldr	r2, [fp, #3600]
	add	r3, r3, r3, lsl #1
	add	r1, r5, r5, lsl #1
	add	r3, r2, r3, lsl #3
	add	r2, r2, r1, lsl #3
.L9886:
.LVL9840:
.LBB20337:
.LBB20338:
	vldr.32	s14, [r3]
.LVL9841:
	vcmpe.f32	s14, s10
	vldr.32	s15, [r3, #4]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s14
	vmovle.f32	s10, s14
.LVL9842:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s12
	vmovle.f32	s11, s14
.LVL9843:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s15
	vmovle.f32	s12, s15
.LVL9844:
	vmrs	APSR_nzcv, FPSCR
.LBE20338:
	add	r3, r3, #24
.LVL9845:
	vmovle.f32	s13, s15
.LVL9846:
	cmp	r2, r3
	bne	.L9886
.LVL9847:
.LBE20337:
.LBB20339:
	ldr	r3, [fp, #3660]
.LVL9848:
	cmp	r3, #0
	beq	.L9887
.LVL9849:
	ldr	r2, [fp, #3648]
	cmp	r3, #1
	str	r2, [sp, #136]
.LVL9850:
	beq	.L10036
.LVL9851:
	ldr	r2, [fp, #3652]
	cmp	r3, #2
	str	r2, [sp, #140]
.LVL9852:
	beq	.L10037
.LVL9853:
	ldr	r3, [fp, #3656]
	mov	r1, #2
	str	r3, [sp, #144]
.LVL9854:
	mov	r3, #3
.LVL9855:
.L9888:
.LBE20339:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	streq	r3, [sp, #76]
	beq	.L9891
	add	r1, r1, #2
	str	r1, [sp, #76]
.L9889:
.LVL9856:
	add	r3, sp, r3, lsl #2
.LVL9857:
	str	r2, [r3, #136]
.LBB20340:
.LVL9858:
.L9891:
.LBB20341:
	vcvt.f64.f32	d7, s10
	vmov.f64	d10, d7
	vcvt.f64.f32	d7, s11
	vmov.f64	d9, d7
	vcvt.f64.f32	d7, s12
	vmov.f64	d11, d7
	vcvt.f64.f32	d7, s13
.LBE20341:
	mov	r7, #0
.LBB20387:
	vmov.f64	d8, d7
.LBB20342:
.LBB20343:
	add	r3, r10, #15808
	add	r3, r3, #56
	str	r3, [sp, #80]
	add	r3, sp, #136
	str	r3, [sp, #72]
	add	r3, sp, #152
	add	r6, sp, #272
	add	r9, r10, #16384
	str	r3, [sp, #68]
	str	fp, [sp, #88]
.LVL9859:
.L9920:
.LBE20343:
.LBE20342:
	ldr	r3, [sp, #72]
	ldr	r4, [r3], #4
	str	r3, [sp, #72]
.LVL9860:
.LBB20380:
.LBI20342:
.LBB20373:
	ldr	r3, [sp, #80]
	cmp	r4, r3
	beq	.L9892
.LVL9861:
.LBB20344:
	ldr	ip, [r10, #740]
	cmp	ip, #0
	movne	r2, #0
	ldrne	r3, [r10, #736]
	beq	.L9894
.LVL9862:
.L9904:
.LBB20345:
	ldrb	r1, [r3]	@ zero_extendqisi2
	cmp	r1, #0
	beq	.L9896
	ldr	r5, [r3, #28]
	cmp	r5, #0
	beq	.L9896
.LVL9863:
.LBB20346:
	ldr	lr, [r3, #20]
	ldr	r1, [r3, #24]
	mul	lr, r1, lr
	cmp	lr, #0
	movgt	r0, #0
	ble	.L9896
.LVL9864:
.L9900:
.LBB20347:
.LBE20347:
.LBB20348:
	cmp	r4, r5
	ldr	r1, [r5, #52]
	beq	.L9898
	cmp	r4, r1
	beq	.L10040
.LBE20348:
	add	r0, r0, #1
.LVL9865:
	cmp	r0, lr
	add	r5, r5, #60
.LVL9866:
	bne	.L9900
.LVL9867:
.L9896:
.LBE20346:
.LBE20345:
	add	r2, r2, #1
.LVL9868:
	cmp	r2, ip
	add	r3, r3, #100
.LVL9869:
	bne	.L9904
.LVL9870:
.L9894:
.LBE20344:
.LBB20355:
	ldr	r3, [sp, #100]
	ldr	r3, [r3, #464]
	cmp	r3, #0
	beq	.L9905
	mov	r2, #0
	ldr	r1, [r3, #-16]
	sub	r3, r3, #4
.LBB20356:
.LBB20357:
.LVL9871:
.LBE20357:
.LBE20356:
	cmp	r1, r2
	ble	.L9905
.L9912:
.LBB20363:
	ldr	r5, [r3, #4]!
.LVL9872:
.LBB20358:
	add	ip, r5, #28
	cmp	r4, ip
	add	r0, r5, #52
	beq	.L10043
.LVL9873:
.LBE20358:
.LBE20363:
.LBB20364:
.LBB20359:
	cmp	r4, r0
	beq	.L10231
.LBE20359:
.LBE20364:
	add	r2, r2, #1
.LVL9874:
.LBB20365:
.LBB20360:
.LBE20360:
.LBE20365:
	cmp	r1, r2
	bgt	.L9912
.LVL9875:
.L9905:
.LBE20355:
.LBB20368:
	ldr	r1, [r9, #3424]
	cmp	r1, #0
	beq	.L9916
	ldr	r2, [r9, #3420]
	mov	r3, #0
	add	r2, r2, #12
	b	.L9915
.LVL9876:
.L9913:
	add	r3, r3, #1
.LVL9877:
	cmp	r3, r1
	add	r2, r2, #264
	beq	.L9916
.LVL9878:
.L9915:
	cmp	r4, r2
	bne	.L9913
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L10249+52
	bl	snprintf
.LVL9879:
.L9914:
.LBE20368:
.LBE20373:
.LBE20380:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL9880:
	mov	r2, #40
	mov	r5, r0
.LVL9881:
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL9882:
	bl	memset
.LVL9883:
	b	.L9895
.LVL9884:
.L10210:
.LBE20387:
.LBE20340:
.LBE20336:
.LBE20335:
.LBB20403:
.LBB20333:
.LBB20316:
.LBB20309:
.LBB20306:
	add	r6, r6, #1
.LVL9885:
	cmp	r2, r6
	bhi	.L9873
.L10228:
.LBE20306:
.LBE20309:
	ldr	r3, [sp, #84]
	ldr	r2, [sp, #96]
	add	r3, r3, #1
	cmp	r3, r2
	str	r3, [sp, #84]
.LVL9886:
	beq	.L9874
	add	r7, r7, #24
	mov	r8, r7
.LBB20310:
.LBB20307:
	mov	r6, #0
.LVL9887:
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	b	.L9856
.LVL9888:
.L10230:
.LBB20303:
.LBB20298:
	ldr	ip, [sp, #64]
	cmp	r1, #0
	mul	lr, ip, lr
	ldr	r0, [sp, #68]
	ldr	r5, [sp, #72]
.LVL9889:
	beq	.L9866
.LVL9890:
.LBB20291:
.LBB20292:
	cmp	lr, #0
	movne	r4, #0
.LVL9891:
	subne	r5, r5, #2
	strne	r8, [sp, #64]
	beq	.L9868
.LVL9892:
.L9872:
	ldrh	ip, [r5, #2]!
	add	r4, r4, #1
.LVL9893:
	add	ip, ip, #1
	tst	ip, #14
	moveq	ip, #1
	movne	ip, #0
.LVL9894:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L9872
.LVL9895:
.L10209:
	ldr	r8, [sp, #64]
.LVL9896:
.L9870:
.LBE20292:
.LBE20291:
	ldr	r5, [sp, #92]
	ldr	lr, [r5, #3204]
.LVL9897:
	add	r4, lr, #1
	and	lr, lr, #15
.LVL9898:
	add	lr, lr, lr, lsl #2
.LVL9899:
	add	lr, r10, lr, lsl #2
	str	r4, [r5, #3204]
.LVL9900:
	add	lr, lr, #19200
	ldrh	r4, [r0, #10]
.LVL9901:
	ldrh	r0, [r0, #8]
	strd	r2, [lr, #68]
.LVL9902:
	str	r1, [lr, #76]
	strh	r4, [lr, #80]	@ movhi
	strh	r0, [lr, #82]	@ movhi
	strb	ip, [lr, #84]
.LVL9903:
.L9864:
.LBE20298:
.LBE20303:
	cmp	ip, #0
	beq	.L10206
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	add	r6, r6, #1
.LVL9904:
	b	.L9856
.LVL9905:
.L9866:
.LBB20304:
.LBB20299:
.LBB20293:
.LBB20294:
	cmp	lr, #0
	movne	r4, r1
.LVL9906:
	subne	r5, r5, #4
	strne	r8, [sp, #64]
	beq	.L9868
.LVL9907:
.L9871:
	ldr	ip, [r5, #4]!
	add	r4, r4, #1
.LVL9908:
	add	ip, ip, #1
	tst	ip, #254
	moveq	ip, #1
	movne	ip, #0
.LVL9909:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L9871
	b	.L10209
.LVL9910:
.L9868:
.LBE20294:
.LBE20293:
	mov	ip, #1
	b	.L9870
.LVL9911:
.L9874:
.LBE20299:
.LBE20304:
.LBE20307:
.LBE20310:
.LBE20316:
.LBB20317:
	ldr	r2, .L10249+56
	mov	r5, r9
	ldrb	r3, [r2]	@ zero_extendqisi2
.LVL9912:
	ldr	r4, [sp, #76]
	cmp	r3, #0
	ldr	r7, [sp, #80]
.LBE20317:
.LVL9913:
.LBB20318:
	bne	.L9879
	b	.L10232
.LVL9914:
.L10233:
.LBE20318:
.LBB20319:
.LBB20320:
	bl	C3D_GetTexEnv
.LVL9915:
	mov	r3, #4
	mov	r2, #2
	mov	r6, r3
.LVL9916:
.L9877:
.LBB20321:
.LBI20321:
.LBB20322:
	strh	r2, [r0, #16]	@ movhi
.LVL9917:
.LBE20322:
.LBE20321:
	mov	r1, #0
	mov	r0, r10
	ldr	r2, [fp, #3840]
	strb	r3, [fp, #3833]
	bl	addHoldDraw
.LVL9918:
.LBE20320:
	subs	r4, r4, r6
.LVL9919:
	beq	.L9875
.LVL9920:
.L9879:
.LBB20327:
	cmp	r4, #3
	mov	r0, #0
	bhi	.L10233
.LVL9921:
	cmp	r4, #1
	beq	.L10234
	bl	C3D_GetTexEnv
.LVL9922:
	mov	r3, #2
	mov	r2, #1
	mov	r6, r3
	b	.L9877
.L10234:
.LVL9923:
	bl	C3D_GetTexEnv
.LVL9924:
.LBB20325:
.LBB20323:
	mov	r1, #0
.LBE20323:
.LBE20325:
	ldr	r2, [fp, #3840]
.LBB20326:
.LBB20324:
	strh	r1, [r0, #16]	@ movhi
.LVL9925:
.LBE20324:
.LBE20326:
	mov	r0, r10
	strb	r4, [fp, #3833]
	bl	addHoldDraw
.LVL9926:
.LBE20327:
.L9875:
.LBE20319:
	mov	r0, #0
	bl	C3D_GetTexEnv
.LVL9927:
.LBB20328:
.LBI20328:
.LBB20329:
	mov	r3, #0
	strh	r3, [r0, #16]	@ movhi
.LVL9928:
.LBE20329:
.LBE20328:
	mov	r3, #1
	strb	r3, [fp, #3833]
	ldr	r3, [fp, #3840]
	str	r3, [sp, #96]
	b	.L9880
.LVL9929:
.L10232:
.LBB20330:
	mov	r3, #1
	mov	r1, r4
	ldr	r0, .L10249+60
	strb	r3, [r2]
	bl	logWarn
.LVL9930:
.LBE20330:
.LBB20331:
	ldr	r4, [fp, #3836]
.LBE20331:
.LBB20332:
.LVL9931:
	cmp	r4, #0
	bne	.L9879
	b	.L9875
.LVL9932:
.L10219:
.LBE20332:
.LBE20333:
.LBE20403:
.LBB20404:
.LBI19720:
.LBB19992:
	add	r8, sp, #272
.LBB19722:
	mov	r4, r0
.LBE19722:
	mov	r5, r8
.LBB19735:
.LBB19723:
.LBB19724:
	mov	r6, r0
.LBE19724:
.LBE19723:
.LBE19735:
	ldr	r2, [fp, #3644]
	add	r7, sp, #152
.LBB19736:
.LBB19737:
	ldr	r3, [r2, #12]
.LBE19737:
.LBE19736:
	str	r2, [sp, #72]
.LVL9933:
.LBB19739:
.LBI19736:
.LBB19738:
	bic	r3, r3, #6
	str	r3, [r2, #12]
.LVL9934:
.LBE19738:
.LBE19739:
	ldr	r3, [sp, #100]
.LBB19740:
.LBB19730:
.LBB19725:
	str	r7, [sp, #76]
.LBE19725:
.LBE19730:
.LBE19740:
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	str	r3, [sp, #68]
.LVL9935:
.LBB19741:
.L9934:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9936:
	mov	lr, r7
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r5, r5, #20
	str	r3, [lr]
.LBB19731:
.LBI19723:
.LBB19726:
	ldr	r3, .L10249+120
.LBE19726:
.LBE19731:
	add	r4, r4, #1
.LVL9937:
.LBB19732:
.LBB19727:
	str	r3, [r5, #-20]
	mvn	r3, #0
.LBE19727:
.LBE19732:
	cmp	r4, #6
.LBB19733:
.LBB19728:
	stmdb	r5, {r3, r6}
.LBE19728:
.LBE19733:
	add	r7, r7, #20
.LBB19734:
.LBB19729:
	str	r6, [r5, #-16]
	str	r6, [r5, #-12]
.LBE19729:
.LBE19734:
.LVL9938:
	bne	.L9934
.LBE19741:
	ldr	r3, [sp, #68]
	ldr	r7, [sp, #76]
	cmp	r3, #2
	beq	.L10235
.LVL9939:
.LBB19742:
.LBI19742:
.LBB19743:
.LBI19743:
.LBB19744:
.LBE19744:
.LBE19743:
.LBB19748:
.LBI19748:
.LBB19749:
.LBE19749:
.LBE19748:
.LBB19751:
.LBI19751:
.LBB19752:
.LBE19752:
.LBE19751:
.LBB19755:
.LBI19755:
.LBB19756:
.LBE19756:
.LBE19755:
.LBE19742:
.LBB19767:
.LBI19767:
.LBB19768:
.LBI19768:
.LBB19769:
.LBE19769:
.LBE19768:
.LBB19773:
.LBI19773:
.LBB19774:
.LBE19774:
.LBE19773:
.LBB19776:
.LBI19776:
.LBB19777:
.LBE19777:
.LBE19776:
.LBB19779:
.LBI19779:
.LBB19780:
.LBE19780:
.LBE19779:
.LBE19767:
.LBB19790:
.LBI19790:
.LBB19791:
.LBI19791:
.LBB19792:
.LBE19792:
.LBE19791:
.LBB19795:
.LBI19795:
.LBB19796:
.LBE19796:
.LBE19795:
.LBB19798:
.LBI19798:
.LBB19799:
.LBE19799:
.LBE19798:
.LBB19801:
.LBI19801:
.LBB19802:
.LBE19802:
.LBE19801:
.LBE19790:
.LBB19809:
.LBI19809:
.LBB19810:
.LBI19810:
.LBB19811:
.LBE19811:
.LBE19810:
.LBB19814:
.LBI19814:
.LBB19815:
.LBE19815:
.LBE19814:
.LBB19817:
.LBI19817:
.LBB19818:
.LBE19818:
.LBE19817:
.LBB19820:
.LBI19820:
.LBB19821:
.LBE19821:
.LBE19820:
.LBE19809:
.LBB19828:
.LBI19828:
.LBB19829:
.LBE19829:
.LBE19828:
.LBB19833:
.LBB19783:
.LBB19770:
	mvn	r3, #0
.LBE19770:
.LBE19783:
.LBE19833:
.LBB19834:
.LBB19759:
.LBB19745:
	mov	r1, #16
.LBE19745:
.LBE19759:
.LBE19834:
.LBB19835:
.LBB19830:
	mov	r0, #223
.LBE19830:
.LBE19835:
.LBB19836:
.LBB19784:
.LBB19771:
	str	r3, [sp, #304]
.LBE19771:
.LBE19784:
.LBE19836:
.LBB19837:
.LBB19823:
.LBB19812:
	str	r3, [sp, #344]
.LBE19812:
.LBE19823:
.LBE19837:
.LBB19838:
.LBB19760:
.LBB19753:
	mov	r2, #4
.LBE19753:
.LBE19760:
.LBE19838:
.LBB19839:
.LBB19785:
.LBB19781:
	mov	r3, #2
.LBE19781:
.LBE19785:
.LBE19839:
.LBB19840:
.LBB19831:
	add	ip, sp, #352
.LVL9940:
.LBE19831:
.LBE19840:
.LBB19841:
.LBB19761:
.LBB19746:
	str	r6, [sp, #288]
.LBE19746:
.LBE19761:
.LBE19841:
.LBB19842:
.LBB19786:
.LBB19772:
	str	r6, [sp, #296]
.LBE19772:
.LBE19786:
.LBB19787:
.LBB19778:
	str	r4, [sp, #300]
.LBE19778:
.LBE19787:
.LBE19842:
.LBB19843:
.LBB19824:
.LBB19819:
	str	r4, [sp, #340]
.LBE19819:
.LBE19824:
.LBE19843:
.LBB19844:
.LBB19804:
.LBB19793:
	str	r6, [sp, #328]
.LBE19793:
.LBE19804:
.LBE19844:
.LBB19845:
.LBB19825:
.LBB19813:
	str	r6, [sp, #336]
.LBE19813:
.LBE19825:
.LBE19845:
.LBB19846:
.LBB19832:
	strh	r0, [ip]	@ movhi
.LVL9941:
.LBE19832:
.LBE19846:
.LBB19847:
.LBI19847:
.LBB19848:
.LBE19848:
.LBE19847:
.LBB19850:
.LBB19762:
.LBB19747:
	str	r1, [sp, #276]
.LBE19747:
.LBE19762:
.LBE19850:
.LBB19851:
.LBB19805:
.LBB19794:
	str	r1, [sp, #316]
.LBE19794:
.LBE19805:
.LBE19851:
.LBB19852:
.LBB19853:
	add	r1, sp, #380
.LBE19853:
.LBE19852:
.LBB19856:
.LBB19763:
.LBB19754:
	str	r2, [sp, #280]
.LBE19754:
.LBE19763:
.LBE19856:
.LBB19857:
.LBB19788:
.LBB19782:
	str	r3, [sp, #308]
.LBE19782:
.LBE19788:
.LBE19857:
.LBB19858:
.LBB19806:
.LBB19800:
	str	r2, [sp, #320]
.LBE19800:
.LBE19806:
.LBE19858:
.LBB19859:
.LBB19854:
	strh	r2, [r1]	@ movhi
.LBE19854:
.LBE19859:
.LBB19860:
.LBB19861:
	add	r2, sp, #368
.LBE19861:
.LBE19860:
.LBB19864:
.LBB19826:
.LBB19822:
	str	r3, [sp, #348]
.LBE19822:
.LBE19826:
.LBE19864:
.LBB19865:
.LBB19862:
	strh	r3, [r2]	@ movhi
.LBE19862:
.LBE19865:
.LBB19866:
.LBB19849:
	mov	r3, #1
	add	r2, sp, #360
	strh	r3, [r2]	@ movhi
.LVL9942:
.LBE19849:
.LBE19866:
.LBB19867:
.LBI19860:
.LBB19863:
.LBE19863:
.LBE19867:
.LBB19868:
.LBI19868:
.LBB19869:
.LBE19869:
.LBE19868:
.LBB19872:
.LBB19764:
.LBB19757:
	ldr	r3, .L10249+84
.LBE19757:
.LBE19764:
.LBE19872:
.LBB19873:
.LBB19870:
	add	r2, sp, #372
.LVL9943:
.LBE19870:
.LBE19873:
.LBB19874:
.LBB19765:
.LBB19758:
	str	r3, [sp, #284]
.LBE19758:
.LBE19765:
.LBE19874:
.LBB19875:
.LBB19807:
.LBB19803:
	str	r3, [sp, #324]
.LBE19803:
.LBE19807:
.LBE19875:
.LBB19876:
.LBB19789:
.LBB19775:
	ldr	r3, .L10249+80
	str	r3, [sp, #292]
.LBE19775:
.LBE19789:
.LBE19876:
.LBB19877:
.LBB19827:
.LBB19816:
	str	r3, [sp, #332]
.LBE19816:
.LBE19827:
.LBE19877:
.LBB19878:
.LBB19766:
.LBB19750:
	ldr	r3, .L10249+64
	str	r3, [sp, #272]
.LBE19750:
.LBE19766:
.LBE19878:
.LBB19879:
.LBB19808:
.LBB19797:
	add	r3, r3, #32
	str	r3, [sp, #312]
.LBE19797:
.LBE19808:
.LBE19879:
.LBB19880:
.LBB19871:
	ldr	r3, .L10249+68
	strh	r3, [r2]	@ movhi
.LVL9944:
.LBE19871:
.LBE19880:
.LBB19881:
.LBI19852:
.LBB19855:
.L9936:
.LBE19855:
.LBE19881:
	ldr	r5, [sp, #100]
.LBB19882:
.LBB19883:
.LBB19884:
.LBB19885:
	mov	r4, #1
.LBE19885:
.LBE19884:
.LBE19883:
.LBE19882:
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL9945:
	mov	r3, r5
	vldr.32	s13, [r5, #656]
	vldr.32	s14, [r5, #660]
	vldr.32	s15, [r5, #664]
	vldr.32	s11, [r5, #668]
.LVL9946:
	vldr.32	s12, [r5, #672]
	ldr	lr, [r3, #684]	@ float
	add	r3, r3, #540
	ldrsb	r2, [r3]
.LVL9947:
.LBB19897:
.LBI19882:
.LBB19892:
.LBB19889:
.LBI19884:
.LBB19886:
.LBE19886:
.LBE19889:
	ldr	r1, .L10249+140
.LBE19892:
.LBE19897:
	ldrsb	r3, [r3, #1]
.LBB19898:
.LBB19893:
.LBB19890:
.LBB19887:
	ldr	ip, .L10249+136
.LBE19887:
.LBE19890:
.LBE19893:
.LBE19898:
	ldr	r6, [r5, #676]	@ float
	ldr	r5, [r5, #680]	@ float
.LBB19899:
.LBB19894:
.LBB19891:
.LBB19888:
	strb	r4, [ip, r2]
.LVL9948:
.LBE19888:
.LBE19891:
.LBE19894:
.LBE19899:
	mov	r0, #0
.LBB19900:
.LBB19895:
	add	r2, r1, r2, lsl #4
.LVL9949:
.LBE19895:
.LBE19900:
.LBB19901:
.LBB19902:
.LBB19903:
.LBB19904:
	strb	r4, [ip, r3]
.LBE19904:
.LBE19903:
	add	r3, r1, r3, lsl #4
.LBE19902:
.LBE19901:
	ldr	r1, [sp, #72]
.LBB19908:
.LBB19896:
	vstr.32	s13, [r2, #12]
	vstr.32	s14, [r2, #8]
	vstr.32	s15, [r2, #4]
	vstr.32	s11, [r2]
.LVL9950:
.LBE19896:
.LBE19908:
.LBB19909:
.LBI19901:
.LBB19907:
.LBB19906:
.LBI19903:
.LBB19905:
.LBE19905:
.LBE19906:
	vstr.32	s12, [r3, #12]
	str	r6, [r3, #8]	@ float
	str	r5, [r3, #4]	@ float
	str	lr, [r3]	@ float
.LVL9951:
.LBE19907:
.LBE19909:
	bl	C3D_TexBind
.LVL9952:
	ldr	r3, [sp, #68]
	mov	r0, r4
	cmp	r3, #2
	beq	.L10236
	ldr	r4, [sp, #72]
	mov	r1, r4
	bl	C3D_TexBind
.LVL9953:
	mov	r1, r4
	mov	r0, #2
	bl	C3D_TexBind
.LVL9954:
.L9938:
.LBB19910:
	mov	r4, #0
.LVL9955:
.L9939:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9956:
	mov	lr, r8
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9957:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r8, r8, #20
	str	r3, [ip]
.LVL9958:
	bne	.L9939
.LBE19910:
	ldr	r3, [sp, #68]
	cmp	r3, #2
	beq	.L9940
	mov	r1, #2
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL9959:
	mov	r0, r10
	ldr	r1, [fp, #3608]
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL9960:
	add	r3, r10, #20480
	mov	r0, #3
	ldrb	r1, [r3, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL9961:
.L9941:
.LBB19911:
	mov	r4, #0
.LVL9962:
.L9942:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9963:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9964:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL9965:
	bne	.L9942
.LVL9966:
.L10211:
.LBE19911:
.LBE19992:
.LBE20404:
.LBB20405:
.LBB20167:
.LBB19997:
	mov	r4, #0
	ldr	r3, .L10249+72
.LBE19997:
	ldr	r0, [fp, #3768]
.LBB19998:
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL9967:
	str	r4, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL9968:
.LBE19998:
	bl	C3D_BindProgram
.LVL9969:
	strb	r4, [r9, #3209]
.LVL9970:
	b	.L9932
.L10221:
.LBE20167:
.LBE20405:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	mov	r0, r10
	cmp	r3, #26
	ldr	r1, [sp, #64]
	beq	.L10237
.LVL9971:
	cmp	r3, #27
	beq	.L10238
	bl	drawProphecyBatch
.LVL9972:
	b	.L9932
.LVL9973:
.L10235:
.LBB20406:
.LBB19993:
.LBB19912:
.LBI19912:
.LBB19913:
.LBI19913:
.LBB19914:
.LBE19914:
.LBE19913:
.LBB19917:
.LBI19917:
.LBB19918:
.LBE19918:
.LBE19917:
.LBB19921:
.LBI19921:
.LBB19922:
.LBE19922:
.LBE19921:
.LBB19924:
.LBI19924:
.LBB19925:
.LBE19925:
.LBE19924:
.LBE19912:
.LBB19935:
.LBI19935:
.LBB19936:
.LBI19936:
.LBB19937:
.LBE19937:
.LBE19936:
.LBB19940:
.LBI19940:
.LBB19941:
.LBE19941:
.LBE19940:
.LBB19944:
.LBI19944:
.LBB19945:
.LBE19945:
.LBE19944:
.LBB19947:
.LBI19947:
.LBB19948:
.LBE19948:
.LBE19947:
.LBB19951:
.LBB19938:
	mvn	r3, #0
	str	r3, [sp, #304]
.LBE19938:
.LBE19951:
.LBB19952:
.LBB19949:
	ldr	r3, [sp, #68]
.LBE19949:
.LBE19952:
.LBE19935:
.LBB19958:
.LBB19959:
	add	r2, sp, #328
.LBE19959:
.LBE19958:
.LBB19962:
.LBB19953:
.LBB19946:
	str	r4, [sp, #300]
.LBE19946:
.LBE19953:
.LBB19954:
.LBB19950:
	str	r3, [sp, #308]
.LVL9974:
.LBE19950:
.LBE19954:
.LBE19962:
.LBB19963:
.LBI19958:
.LBB19960:
.LBE19960:
.LBE19963:
.LBB19964:
.LBB19928:
.LBB19915:
	str	r6, [sp, #288]
.LBE19915:
.LBE19928:
.LBE19964:
.LBB19965:
.LBB19955:
.LBB19939:
	str	r6, [sp, #296]
.LBE19939:
.LBE19955:
.LBE19965:
.LBB19966:
.LBB19961:
	strh	r3, [r2]	@ movhi
.LVL9975:
.LBE19961:
.LBE19966:
.LBB19967:
.LBI19967:
.LBB19968:
.LBE19968:
.LBE19967:
.LBB19970:
.LBB19929:
.LBB19923:
	mov	r3, #4
	str	r3, [sp, #280]
.LBE19923:
.LBE19929:
.LBB19930:
.LBB19916:
	mov	r3, #16
	str	r3, [sp, #276]
.LBE19916:
.LBE19930:
.LBE19970:
.LBB19971:
.LBB19969:
	mov	r3, #3
	add	r2, sp, #332
.LVL9976:
	strh	r3, [r2]	@ movhi
.LVL9977:
.LBE19969:
.LBE19971:
.LBB19972:
.LBI19972:
.LBB19973:
.LBE19973:
.LBE19972:
.LBB19976:
.LBB19977:
	mov	r3, #1
	add	r2, sp, #348
.LVL9978:
	strh	r3, [r2, #2]	@ movhi
.LBE19977:
.LBE19976:
.LBB19980:
.LBB19974:
	ldr	r3, [sp, #336]
.LBE19974:
.LBE19980:
	ldr	r4, [sp, #100]
.LVL9979:
.LBB19981:
.LBB19975:
	bic	r3, r3, #16711680
	bic	r3, r3, #53248
	orr	r3, r3, #8192
	str	r3, [sp, #336]
.LVL9980:
.LBE19975:
.LBE19981:
.LBB19982:
.LBI19976:
.LBB19978:
.LBE19978:
.LBE19982:
.LBB19983:
.LBB19931:
.LBB19919:
	ldr	r3, .L10249+76
.LBE19919:
.LBE19931:
.LBE19983:
	ldr	ip, [sp, #72]
.LBB19984:
.LBB19932:
.LBB19920:
	str	r3, [sp, #272]
.LBE19920:
.LBE19932:
.LBE19984:
.LBB19985:
.LBB19956:
.LBB19942:
	ldr	r3, .L10249+80
.LBE19942:
.LBE19956:
.LBE19985:
	add	lr, r4, #632
.LBB19986:
.LBB19957:
.LBB19943:
	str	r3, [sp, #292]
.LBE19943:
.LBE19957:
.LBE19986:
.LBB19987:
.LBB19933:
.LBB19926:
	ldr	r3, .L10249+84
.LBE19926:
.LBE19933:
.LBE19987:
.LBB19988:
.LBB19979:
	add	r2, r2, #2
.LBE19979:
.LBE19988:
.LBB19989:
.LBB19934:
.LBB19927:
	str	r3, [sp, #284]
.LBE19927:
.LBE19934:
.LBE19989:
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
.LVL9981:
	ldm	ip, {r0, r1}
	stm	lr, {r0, r1}
.LVL9982:
.LBB19990:
.LBI19990:
.LBB19991:
	ldr	r3, [r4, #644]
	orr	r3, r3, #6
	str	r3, [r4, #644]
.LVL9983:
	b	.L9936
.LVL9984:
.L10040:
.LBE19991:
.LBE19990:
.LBE19993:
.LBE20406:
.LBB20407:
.LBB20398:
.LBB20393:
.LBB20388:
.LBB20381:
.LBB20374:
.LBB20369:
.LBB20353:
.LBB20351:
.LBB20349:
	ldr	r3, .L10249+100
.LVL9985:
.L9899:
	ldrb	ip, [r5, #41]	@ zero_extendqisi2
	ldr	lr, .L10249+152
	cmp	ip, #0
	ldr	r1, .L10249+88
	movne	r1, lr
	ldr	ip, [r5, #24]
	str	r0, [sp, #4]
	str	r2, [sp]
	str	r1, [sp, #8]
	mov	r0, r6
.LVL9986:
	mov	r1, #160
	ldr	r2, .L10249+92
.LVL9987:
	str	ip, [sp, #12]
	bl	snprintf
.LVL9988:
	ldr	fp, [r5, #56]
.LVL9989:
.L9902:
.LBE20349:
.LBE20351:
.LBE20353:
.LBE20369:
.LBE20374:
.LBE20381:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL9990:
	mov	r5, r0
.LVL9991:
	mov	r2, #40
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL9992:
	bl	memset
.LVL9993:
	cmp	fp, #0
	cmpne	r5, fp
	bne	.L10239
.LVL9994:
.L9895:
	ldr	r3, [sp, #68]
	str	r5, [sp, #56]
	str	r3, [sp, #60]
	ldrh	r3, [r4, #8]
	ldr	r0, .L10249+96
	str	r3, [sp, #52]
	ldrh	r3, [r4, #10]
	str	r3, [sp, #48]
	ldrb	r3, [r4, #4]	@ zero_extendqisi2
	and	r3, r3, #15
	str	r3, [sp, #44]
	ldr	r3, [r4]
	vstr.64	d8, [sp, #24]
	vstr.64	d11, [sp, #16]
	vstr.64	d9, [sp, #8]
	vstr.64	d10, [sp]
	str	r3, [sp, #40]
	str	r7, [sp, #32]
	str	r6, [sp, #36]
	ldr	r3, [sp, #64]
	ldr	r2, [r9, #3512]
	ldr	r1, [r8, #348]
	bl	logInfo
.LVL9995:
.LBE20388:
	ldr	r3, [sp, #76]
	add	r7, r7, #1
.LVL9996:
	cmp	r7, r3
	bne	.L9920
	ldr	fp, [sp, #88]
	b	.L9885
.LVL9997:
.L9898:
.LBB20389:
.LBB20382:
.LBB20375:
.LBB20370:
.LBB20354:
.LBB20352:
.LBB20350:
	ldr	ip, .L10249+100
	cmp	r4, r1
	ldr	r3, .L10249+104
.LVL9998:
	moveq	r3, ip
	b	.L9899
.LVL9999:
.L9892:
.LBE20350:
.LBE20352:
.LBE20354:
.LBE20370:
	ldr	r3, .L10249+108
.LBE20375:
.LBE20382:
	mov	r2, #40
.LBB20383:
.LBB20376:
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
.LVL10000:
.LBE20376:
.LBE20383:
	ldr	r0, [sp, #68]
	mov	r1, #0
	bl	memset
.LVL10001:
	mov	r5, #0
	b	.L9895
.LVL10002:
.L10239:
	mov	r3, fp
	mov	r1, #40
	ldr	r2, .L10249+112
	ldr	r0, [sp, #68]
	bl	snprintf
.LVL10003:
	b	.L9895
.LVL10004:
.L10218:
.LBE20389:
.LBE20393:
.LBE20398:
.LBE20407:
.LBB20408:
.LBB19719:
.LBB19711:
	mov	r0, #1
	ldr	r2, [r5]
	strb	r0, [r3]
	ldr	r1, [r4]
	ldr	r0, .L10249+116
	bl	logWarn
.LVL10005:
	b	.L9931
.L10217:
.LBE19711:
	mov	r0, #16384
	bl	CtrGpu_canWrapCommandBuffer
.LVL10006:
	cmp	r0, #0
	beq	.L9927
	mov	r0, r10
	bl	flushVertexCache
.LVL10007:
.LBB19712:
.LBI19712:
.LBB19713:
	mov	r3, #0
	str	r3, [r9, #3544]
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9928
	mov	r1, #1
	mov	r0, r10
	bl	reserveGxCommands.part.0.constprop.0
.LVL10008:
.L9928:
.LBE19713:
.LBE19712:
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	bls	.L9922
	mov	r0, #0
	bl	C3D_FrameSplit
.LVL10009:
	bl	CtrGpu_wrapCommandBuffer
.LVL10010:
	mov	r1, #0
	ldr	r2, [sp, #100]
	ldr	r3, [r2, #792]
	add	r3, r3, #1
	str	r3, [r2, #792]
.LBB19714:
	ldr	r3, [r9, #3424]
.LBE19714:
	strb	r1, [r9, #3540]
.LBB19715:
	cmp	r3, r1
.LBE19715:
	strb	r1, [r9, #3552]
.LBB19716:
.LVL10011:
	beq	.L9929
	ldr	r2, [r9, #3420]
	add	r3, r3, r3, lsl #5
	add	r3, r2, r3, lsl #3
.LVL10012:
.L9930:
	strb	r1, [r2, #41]
	add	r2, r2, #264
	cmp	r3, r2
	bne	.L9930
.L9929:
.LBE19716:
.LVL10013:
.LBB19717:
.LBI19717:
.LBB19718:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9922
	mov	r0, r10
	bl	applyAllState
.LVL10014:
	b	.L9922
.LVL10015:
.L10220:
.LBE19718:
.LBE19717:
.LBE19719:
.LBE20408:
.LBB20409:
.LBI19995:
.LBB20168:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10016:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
	add	r0, r10, #15808
	lsrne	r3, r3, #5
.LVL10017:
.LBB19999:
.LBI19999:
.LBB20000:
.LBE20000:
.LBE19999:
	add	r0, r0, #56
.LBB20005:
.LBB20001:
	cmp	r1, r0
	moveq	r2, #0
	andne	r2, r3, #1
	add	r7, sp, #272
.LBE20001:
.LBE20005:
.LBB20006:
	mov	r5, #0
.LBE20006:
.LBB20019:
.LBB20020:
	mov	r4, r7
.LBE20020:
.LBE20019:
.LBB20022:
.LBB20002:
	ldr	lr, [r1, #12]
	rsb	r2, r2, #0
	bic	lr, lr, #6
	and	r2, r2, #6
.LBE20002:
.LBE20022:
	ldr	ip, [r8, #2324]
.LBB20023:
.LBB20003:
	orr	r2, r2, lr
.LBE20003:
.LBE20023:
	ldr	r0, [r8, #2328]
.LBB20024:
.LBB20004:
	str	r2, [r1, #12]
.LVL10018:
.LBE20004:
.LBE20024:
.LBB20025:
.LBI20025:
.LBB20026:
	ldr	r2, [ip, #12]
	rsb	r3, r3, #0
.LVL10019:
	and	r3, r3, #6
.LVL10020:
	bic	r2, r2, #6
	orr	r2, r2, r3
	str	r2, [ip, #12]
.LVL10021:
.LBE20026:
.LBE20025:
.LBB20027:
.LBI20019:
.LBB20021:
	ldr	r2, [r0, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r0, #12]
.LVL10022:
.LBE20021:
.LBE20027:
.LBB20028:
.LBB20007:
.LBB20008:
	str	r1, [sp, #72]
	str	r6, [sp, #76]
.LVL10023:
.L9946:
.LBE20008:
.LBE20007:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10024:
	mov	lr, r6
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB20014:
.LBB20009:
	ldr	r2, .L10249+120
.LBE20009:
.LBE20014:
	str	r3, [lr]
.LBB20015:
.LBI20007:
.LBB20010:
	mov	r3, #0
.LBE20010:
.LBE20015:
	add	r4, r4, #20
.LBB20016:
.LBB20011:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE20011:
.LBE20016:
	add	r5, r5, #1
.LVL10025:
	cmp	r5, #6
.LBB20017:
.LBB20012:
	strd	r2, [r4, #-8]
.LBE20012:
.LBE20017:
	add	r6, r6, #20
.LBB20018:
.LBB20013:
	str	r3, [r4, #-12]
.LBE20013:
.LBE20018:
.LVL10026:
	bne	.L9946
.LBE20028:
	ldrb	r2, [r8, #2320]	@ zero_extendqisi2
	ldrb	r3, [r8, #2396]	@ zero_extendqisi2
	cmp	r2, #1
	ldr	r1, [sp, #72]
	ldr	r6, [sp, #76]
	lsl	r3, r3, #24
.LVL10027:
	beq	.L10240
	cmp	r2, #4
	beq	.L10241
.LVL10028:
.LBB20029:
.LBI20029:
.LBB20030:
.LBE20030:
.LBE20029:
.LBB20032:
.LBB20033:
	mov	r2, #95
.LBE20033:
.LBE20032:
.LBB20036:
.LBB20037:
	str	r3, [sp, #344]
.LBE20037:
.LBE20036:
.LBB20039:
.LBB20040:
	mov	r3, #1
.LVL10029:
.LBE20040:
.LBE20039:
.LBB20043:
.LBB20034:
	add	r0, sp, #312
	strh	r2, [r0]	@ movhi
.LBE20034:
.LBE20043:
.LBB20044:
.LBB20041:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE20041:
.LBE20044:
.LBB20045:
.LBB20046:
	add	r2, sp, #340
	strh	r3, [r2]	@ movhi
.LBE20046:
.LBE20045:
.LBB20048:
.LBB20049:
	mov	r3, #239
	add	r2, sp, #332
	strh	r3, [r2]	@ movhi
.LBE20049:
.LBE20048:
.LBB20051:
.LBB20052:
	ldr	r3, [sp, #296]
.LBE20052:
.LBE20051:
.LBB20055:
.LBB20056:
	add	r0, sp, #316
.LBE20056:
.LBE20055:
.LBB20062:
.LBB20053:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #512
	str	r3, [sp, #296]
.LBE20053:
.LBE20062:
.LBB20063:
.LBB20057:
	add	r3, sp, #316
	ldrh	r2, [r3]
.LBE20057:
.LBE20063:
.LBB20064:
.LBB20065:
	add	r3, sp, #336
	ldrh	r3, [r3]
.LBE20065:
.LBE20064:
.LBB20070:
.LBB20058:
	bic	r2, r2, #4032
	bic	r2, r2, #15
.LBE20058:
.LBE20070:
.LBB20071:
.LBB20066:
	bic	r3, r3, #4048
.LBE20066:
.LBE20071:
.LBB20072:
.LBB20059:
	orr	r2, r2, #48
.LBE20059:
.LBE20072:
.LBB20073:
.LBB20067:
	bic	r3, r3, #15
.LBE20067:
.LBE20073:
.LBB20074:
.LBB20060:
	strh	r2, [r0]	@ movhi
.LBE20060:
.LBE20074:
.LBB20075:
.LBB20068:
	orr	r3, r3, #32
	add	r2, sp, #336
	strh	r3, [r2]	@ movhi
.LBE20068:
.LBE20075:
.LBB20076:
.LBB20031:
	ldr	r3, .L10249+124
	str	r3, [sp, #272]
.LVL10030:
.LBE20031:
.LBE20076:
.LBB20077:
.LBI20077:
.LBB20078:
	ldr	r3, .L10249+172
	str	r3, [sp, #280]
.LVL10031:
.LBE20078:
.LBE20077:
.LBB20079:
.LBI20079:
.LBB20080:
.LBE20080:
.LBE20079:
.LBB20082:
.LBI20051:
.LBB20054:
.LBE20054:
.LBE20082:
.LBB20083:
.LBI20083:
.LBB20084:
.LBE20084:
.LBE20083:
.LBB20086:
.LBB20081:
	ldr	r3, .L10249+128
	str	r3, [sp, #292]
.LBE20081:
.LBE20086:
.LBB20087:
.LBB20085:
	ldr	r3, .L10249+132
	str	r3, [sp, #300]
.LVL10032:
.LBE20085:
.LBE20087:
.LBB20088:
.LBI20032:
.LBB20035:
.LBE20035:
.LBE20088:
.LBB20089:
.LBI20055:
.LBB20061:
.LBE20061:
.LBE20089:
.LBB20090:
.LBI20039:
.LBB20042:
.LBE20042:
.LBE20090:
.LBB20091:
.LBI20048:
.LBB20050:
.LBE20050:
.LBE20091:
.LBB20092:
.LBI20064:
.LBB20069:
.LBE20069:
.LBE20092:
.LBB20093:
.LBI20045:
.LBB20047:
.LBE20047:
.LBE20093:
.LBB20094:
.LBI20036:
.LBB20038:
.L9948:
.LBE20038:
.LBE20094:
	ldr	r0, [r8, #2312]
	str	r1, [sp, #68]
	bl	C3D_BindProgram
.LVL10033:
.LBB20095:
.LBB20096:
.LBB20097:
.LBB20098:
.LBB20099:
.LBB20100:
	mov	lr, #1
.LBE20100:
.LBE20099:
.LBE20098:
.LBE20097:
	add	r0, r10, #22784
	ldrsb	r3, [r0, #12]
	ldr	ip, .L10249+136
	ldr	r2, .L10249+140
	ldr	r1, [sp, #68]
	add	ip, r3, ip
	add	r2, r2, r3, lsl #4
	add	r3, r0, #28
	add	r0, r0, #92
.LVL10034:
.L9950:
	vldr.32	s14, [r3]
	vldr.32	s15, [r3, #4]
	ldr	r5, [r3, #8]	@ float
	ldr	r4, [r3, #12]	@ float
.LVL10035:
.LBB20107:
.LBI20097:
.LBB20105:
.LBB20103:
.LBI20099:
.LBB20101:
.LBE20101:
.LBE20103:
.LBE20105:
.LBE20107:
.LBE20096:
	add	r3, r3, #16
.LVL10036:
	cmp	r3, r0
.LBB20109:
.LBB20108:
.LBB20106:
	vstr.32	s14, [r2, #12]
	vstr.32	s15, [r2, #8]
	str	r5, [r2, #4]	@ float
.LBB20104:
.LBB20102:
	strb	lr, [ip], #1
.LVL10037:
.LBE20102:
.LBE20104:
	str	r4, [r2], #16	@ float
.LVL10038:
.LBE20106:
.LBE20108:
.LBE20109:
	bne	.L9950
.LBE20095:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10039:
	mov	r0, #1
	ldr	r1, [r8, #2324]
	bl	C3D_TexBind
.LVL10040:
	mov	r0, #2
	ldr	r1, [r8, #2328]
	bl	C3D_TexBind
.LVL10041:
.LBB20110:
	mov	r4, #0
.LVL10042:
.L9951:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10043:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10044:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10045:
	bne	.L9951
.LBE20110:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9952
.LVL10046:
.LBB20111:
.LBI20111:
.LBB20112:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9952
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10242
.LVL10047:
.L9952:
.LBE20112:
.LBE20111:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10048:
.L9953:
.LBB20113:
	mov	r4, #0
.LVL10049:
.L9954:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10050:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10051:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10052:
	bne	.L9954
	b	.L10211
.LVL10053:
.L9940:
.LBE20113:
.LBE20168:
.LBE20409:
.LBB20410:
.LBB19994:
	mov	r5, #1
	mov	r2, r4
	mov	r4, #0
.LVL10054:
	mov	r3, #7
	mov	r1, r4
	mov	r0, r4
	strd	r4, [sp]
	bl	C3D_AlphaBlend
.LVL10055:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10056:
	mov	r2, r5
	mov	r3, r4
	mov	r1, r4
	mov	r0, r4
	str	r4, [sp, #4]
	str	r5, [sp]
	bl	C3D_AlphaBlend
.LVL10057:
	b	.L9941
.LVL10058:
.L10236:
	add	r1, r10, #29184
	add	r1, r1, #120
	bl	C3D_TexBind
.LVL10059:
	b	.L9938
.LVL10060:
.L10043:
.LBE19994:
.LBE20410:
.LBB20411:
.LBB20399:
.LBB20394:
.LBB20390:
.LBB20384:
.LBB20377:
.LBB20371:
.LBB20366:
.LBB20361:
	mov	r0, #120
	mov	fp, #0
.LVL10061:
.L9907:
	ldrb	r2, [r5, #22]	@ zero_extendqisi2
.LVL10062:
	add	r3, r5, fp
	ldrb	ip, [r3, #76]	@ zero_extendqisi2
	ldrb	lr, [r5, #20]	@ zero_extendqisi2
	ldr	r3, .L10249+152
	cmp	r2, #0
	ldr	r1, .L10249+156
	moveq	r1, r3
	cmp	lr, #0
	ldr	r2, .L10249+160
	moveq	r2, r3
	cmp	ip, #0
	ldr	lr, .L10249+164
	movne	lr, r3
	ldmib	r5, {r3, ip}
	str	lr, [sp, #84]
	ldr	lr, [r5, #84]
	str	lr, [sp, #36]
	ldrsh	lr, [r5, #14]
	str	lr, [sp, #32]
	ldrsh	lr, [r5, #12]
	str	lr, [sp, #28]
	ldrsh	lr, [r5, #18]
	str	lr, [sp, #24]
	ldrsh	lr, [r5, #16]
	str	r0, [sp, #4]
	str	lr, [sp, #20]
	ldr	lr, [sp, #84]
	str	r1, [sp, #8]
	str	r2, [sp, #12]
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L10249+168
	str	ip, [sp]
	str	lr, [sp, #16]
	add	r5, r5, fp, lsl #2
.LVL10063:
	bl	snprintf
.LVL10064:
	ldr	fp, [r5, #92]
.LVL10065:
	b	.L9902
.LVL10066:
.L10240:
.LBE20361:
.LBE20366:
.LBE20371:
.LBE20377:
.LBE20384:
.LBE20390:
.LBE20394:
.LBE20399:
.LBE20411:
.LBB20412:
.LBB20169:
.LBB20114:
.LBI20114:
.LBB20115:
.LBE20115:
.LBE20114:
.LBB20117:
.LBI20117:
.LBB20118:
.LBE20118:
.LBE20117:
.LBB20121:
.LBI20121:
.LBB20122:
.LBE20122:
.LBE20121:
.LBB20124:
.LBB20125:
	str	r3, [sp, #304]
.LBE20125:
.LBE20124:
.LBB20127:
.LBB20119:
	ldr	r3, [sp, #276]
.LVL10067:
.LBE20119:
.LBE20127:
.LBB20128:
.LBB20129:
	add	r2, sp, #296
.LBE20129:
.LBE20128:
.LBB20132:
.LBB20120:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #276]
.LBE20120:
.LBE20132:
.LBB20133:
.LBB20130:
	add	r3, sp, #296
	ldrh	r3, [r3]
	bic	r3, r3, #4048
	bic	r3, r3, #15
	orr	r3, r3, #32
	strh	r3, [r2]	@ movhi
.LBE20130:
.LBE20133:
.LBB20134:
.LBB20123:
	ldr	r3, .L10249+172
	str	r3, [sp, #280]
.LVL10068:
.LBE20123:
.LBE20134:
.LBB20135:
.LBI20135:
.LBB20136:
.LBE20136:
.LBE20135:
.LBB20138:
.LBB20139:
	str	r3, [sp, #300]
.LBE20139:
.LBE20138:
.LBB20141:
.LBB20116:
	ldr	r3, .L10249+176
	str	r3, [sp, #272]
.LBE20116:
.LBE20141:
.LBB20142:
.LBB20137:
	ldr	r3, .L10249+180
	str	r3, [sp, #292]
.LVL10069:
.LBE20137:
.LBE20142:
.LBB20143:
.LBI20128:
.LBB20131:
.LBE20131:
.LBE20143:
.LBB20144:
.LBI20138:
.LBB20140:
.LBE20140:
.LBE20144:
.LBB20145:
.LBI20124:
.LBB20126:
	b	.L9948
.LVL10070:
.L10222:
.LBE20126:
.LBE20145:
.LBE20169:
.LBE20412:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawShoujoBatch
.LVL10071:
	b	.L9932
.L10223:
.LVL10072:
.LBB20413:
.LBI20413:
.LBB20414:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r6, [fp, #3644]
.LVL10073:
	cmp	r3, #0
	beq	.L9960
.LVL10074:
	cmp	r3, #2
	bne	.L9962
.LVL10075:
.L9961:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r6, r3
	movne	r3, #6
	moveq	r3, #0
.L9963:
.LVL10076:
.LBB20415:
.LBI20415:
.LBB20416:
.LBE20416:
.LBE20415:
.LBB20418:
	mov	r5, #0
	add	r2, sp, #272
.LBE20418:
.LBB20427:
.LBB20417:
	mov	r4, r2
	str	r2, [sp, #72]
	ldr	r2, [r6, #12]
	add	r7, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r7, [sp, #68]
	str	r3, [r6, #12]
.LVL10077:
.LBE20417:
.LBE20427:
.LBB20428:
.L9964:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10078:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB20419:
.LBB20420:
	ldr	r2, .L10251+4
.LBE20420:
.LBE20419:
	str	r3, [lr]
.LBB20424:
.LBI20419:
.LBB20421:
	mov	r3, #0
.LBE20421:
.LBE20424:
	add	r4, r4, #20
.LBB20425:
.LBB20422:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE20422:
.LBE20425:
	add	r5, r5, #1
.LVL10079:
	cmp	r5, #6
.LBB20426:
.LBB20423:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE20423:
.LBE20426:
.LVL10080:
	bne	.L9964
.LBE20428:
.LVL10081:
.LBB20429:
.LBI20429:
.LBB20430:
.LBE20430:
.LBE20429:
.LBB20433:
.LBB20431:
	ldr	r3, .L10251+8
.LBE20431:
.LBE20433:
	ldr	r0, [r8, #2312]
.LBB20434:
.LBB20432:
	str	r3, [sp, #272]
.LVL10082:
.LBE20432:
.LBE20434:
.LBB20435:
.LBI20435:
.LBB20436:
	ldr	r3, .L10251+12
	str	r3, [sp, #280]
.LVL10083:
.LBE20436:
.LBE20435:
	bl	C3D_BindProgram
.LVL10084:
.LBB20437:
	mov	ip, #0
.LBB20438:
.LBB20439:
.LBB20440:
.LBB20441:
.LBB20442:
	mov	lr, #1
.LBE20442:
.LBE20441:
.LBE20440:
.LBE20439:
	add	r3, r10, #22784
	ldrsb	r3, [r3, #12]
	ldr	r0, .L10251+16
	ldr	r2, .L10251+20
	add	r0, r3, r0
	add	r2, r2, r3, lsl #4
.LVL10085:
.L9965:
	and	r3, ip, #1
	add	r3, r10, r3, lsl #4
	add	r3, r3, #22528
	ldr	r5, [r3, #116]	@ float
	ldr	r4, [r3, #120]	@ float
	ldr	r1, [r3, #124]	@ float
.LBE20438:
	add	ip, ip, #1
.LVL10086:
.LBB20449:
	ldr	r3, [r3, #128]	@ float
.LBE20449:
	cmp	ip, #4
.LBB20450:
.LVL10087:
.LBB20448:
.LBI20439:
.LBB20447:
.LBB20445:
.LBI20441:
.LBB20443:
.LBE20443:
.LBE20445:
	str	r5, [r2, #12]	@ float
	str	r4, [r2, #8]	@ float
	str	r1, [r2, #4]	@ float
.LBB20446:
.LBB20444:
	strb	lr, [r0], #1
.LVL10088:
.LBE20444:
.LBE20446:
	str	r3, [r2], #16	@ float
.LVL10089:
.LBE20447:
.LBE20448:
.LBE20450:
	bne	.L9965
.LBE20437:
.LBB20451:
	mov	r4, #0
.LBE20451:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10090:
	mov	r1, r6
	mov	r0, #1
	bl	C3D_TexBind
.LVL10091:
.LBB20452:
	ldr	r5, [sp, #72]
.LVL10092:
.L9966:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10093:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10094:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10095:
	bne	.L9966
.LBE20452:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9967
.LVL10096:
.LBB20453:
.LBI20453:
.LBB20454:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9967
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10243
.LVL10097:
.L9967:
.LBE20454:
.LBE20453:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10098:
.L9968:
.LBB20455:
	mov	r4, #0
.LVL10099:
.L9969:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10100:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10101:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10102:
	bne	.L9969
	b	.L10212
.LVL10103:
.L9960:
.LBE20455:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9961
.LVL10104:
.L9962:
.LBE20414:
.LBE20413:
.LBB20459:
.LBB20170:
.LBB20146:
	mov	r3, #0
	b	.L9963
.LVL10105:
.L10225:
.LBE20146:
.LBE20170:
.LBE20459:
.LBB20460:
.LBI20460:
.LBB20461:
.LBB20462:
	mov	r7, r4
	add	r2, sp, #272
.LBE20462:
	mov	r4, r2
.LBB20471:
.LBB20463:
.LBB20464:
	mov	r5, r7
	add	r3, sp, #152
.LBE20464:
.LBE20463:
.LBE20471:
	ldr	r6, [fp, #3644]
.LVL10106:
.LBB20472:
	str	r3, [sp, #76]
	str	r2, [sp, #72]
.LBE20472:
	str	r3, [sp, #68]
.LVL10107:
.L9981:
.LBB20473:
	mov	r0, r7
	bl	C3D_GetTexEnv
.LVL10108:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r4, r4, #20
	str	r3, [lr]
.LBB20468:
.LBI20463:
.LBB20465:
	ldr	r3, .L10251+4
.LBE20465:
.LBE20468:
	add	r7, r7, #1
.LVL10109:
.LBB20469:
.LBB20466:
	str	r3, [r4, #-20]
	mvn	r3, #0
.LBE20466:
.LBE20469:
	cmp	r7, #6
.LBB20470:
.LBB20467:
	stmdb	r4, {r3, r5}
	str	r5, [r4, #-16]
	str	r5, [r4, #-12]
.LBE20467:
.LBE20470:
.LVL10110:
	bne	.L9981
.LBE20473:
	ldrb	r7, [r8, #2401]	@ zero_extendqisi2
.LVL10111:
	cmp	r7, #1
	beq	.L10244
	cmp	r7, #2
	str	r5, [sp]
	beq	.L10245
.LVL10112:
.LBB20474:
.LBI20474:
.LBB20475:
.LBE20475:
.LBE20474:
.LBB20478:
.LBI20478:
.LBB20479:
	mov	r4, #1
.LBE20479:
.LBE20478:
	mov	r1, #0
.LBB20482:
.LBB20476:
	ldr	r3, .L10251+24
.LBE20476:
.LBE20482:
.LBB20483:
.LBB20480:
	add	r0, sp, #280
.LBE20480:
.LBE20483:
	mov	r2, #4
.LBB20484:
.LBB20477:
	str	r3, [sp, #272]
.LBE20477:
.LBE20484:
	str	r4, [sp, #4]
	mov	r3, #2
.LBB20485:
.LBB20481:
	strh	r4, [r0]	@ movhi
.LVL10113:
.LBE20481:
.LBE20485:
	mov	r0, r1
	bl	C3D_AlphaBlend
.LVL10114:
	ldr	r6, [sp, #100]
.LVL10115:
	add	r5, r10, #22784
	ldr	r0, [r6, #536]
	bl	C3D_BindProgram
.LVL10116:
.LBB20486:
.LBB20487:
	mov	r1, #1065353216
	mov	r2, #0
.LBE20487:
.LBE20486:
	add	ip, r6, #540
	ldrsb	ip, [ip]
.LVL10117:
.LBB20497:
.LBI20486:
.LBB20494:
.LBB20488:
.LBI20488:
.LBB20489:
.LBE20489:
.LBE20488:
	ldr	r3, .L10251+20
.LBB20492:
.LBB20490:
	ldr	lr, .L10251+16
.LBE20490:
.LBE20492:
	add	r3, r3, ip, lsl #4
.LBE20494:
.LBE20497:
	mov	r0, #0
.LBB20498:
.LBB20495:
	str	r1, [r3, #12]	@ float
	str	r1, [r3, #8]	@ float
.LBE20495:
.LBE20498:
	add	r1, r5, #112
.LBB20499:
.LBB20496:
.LBB20493:
.LBB20491:
	strb	r4, [lr, ip]
.LVL10118:
.LBE20491:
.LBE20493:
	str	r2, [r3, #4]	@ float
	str	r2, [r3]	@ float
.LVL10119:
.LBE20496:
.LBE20499:
	bl	C3D_TexBind
.LVL10120:
	mov	r0, r4
	add	r1, r5, #136
	bl	C3D_TexBind
.LVL10121:
.L9985:
.LBB20500:
	mov	r4, #0
	ldr	r5, [sp, #72]
.LVL10122:
.L9987:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10123:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10124:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10125:
	bne	.L9987
.LBE20500:
.LBB20501:
	mov	r4, #0
.LVL10126:
.LBE20501:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10127:
.LBB20502:
	ldr	r5, [sp, #76]
.LVL10128:
.L9988:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10129:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10130:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10131:
	bne	.L9988
.LBE20502:
	cmp	r7, #2
	beq	.L9989
.LVL10132:
.LBB20503:
	mov	r1, #0
	ldr	r3, .L10251+28
.LBE20503:
	ldr	r0, [fp, #3768]
.LBB20504:
	str	r1, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10133:
	str	r1, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10134:
.LBE20504:
	bl	C3D_BindProgram
.LVL10135:
.L9989:
	ldrb	r3, [r8, #2401]	@ zero_extendqisi2
	cmp	r3, #1
	beq	.L9990
	mov	r0, r10
	bl	applyBlend
.LVL10136:
.L9990:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L9932
.L10224:
.LBE20461:
.LBE20460:
.LVL10137:
.LBB20587:
.LBI20587:
.LBB20588:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10138:
	cmp	r3, #0
	beq	.L9971
.LVL10139:
	cmp	r3, #2
	bne	.L9973
.LVL10140:
.L9972:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r1, r3
	movne	r3, #6
	moveq	r3, #0
.L9974:
.LVL10141:
.LBB20589:
.LBI20589:
.LBB20590:
	add	r7, sp, #272
.LBE20590:
.LBE20589:
.LBB20592:
	mov	r5, #0
.LBE20592:
.LBB20601:
.LBB20591:
	mov	r4, r7
	ldr	r2, [r1, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r1, #12]
.LVL10142:
.LBE20591:
.LBE20601:
.LBB20602:
.L9975:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10143:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB20593:
.LBB20594:
	ldr	r2, .L10251+4
.LBE20594:
.LBE20593:
	str	r3, [lr]
.LBB20598:
.LBI20593:
.LBB20595:
	mov	r3, #0
.LBE20595:
.LBE20598:
	add	r4, r4, #20
.LBB20599:
.LBB20596:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE20596:
.LBE20599:
	add	r5, r5, #1
.LVL10144:
	cmp	r5, #6
.LBB20600:
.LBB20597:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE20597:
.LBE20600:
.LVL10145:
	bne	.L9975
.LBE20602:
.LVL10146:
.LBB20603:
.LBI20603:
.LBB20604:
.LBE20604:
.LBE20603:
.LBB20606:
.LBI20606:
.LBB20607:
.LBE20607:
.LBE20606:
.LBB20609:
.LBI20609:
.LBB20610:
.LBE20610:
.LBE20609:
.LBB20613:
.LBB20614:
	mov	r1, #62
.LBE20614:
.LBE20613:
.LBB20617:
.LBB20611:
	mov	r3, #2
.LBE20611:
.LBE20617:
.LBB20618:
.LBB20619:
	mov	r2, #253
.LBE20619:
.LBE20618:
.LBB20622:
.LBB20615:
	add	r0, sp, #292
	strh	r1, [r0]	@ movhi
.LBE20615:
.LBE20622:
.LBB20623:
.LBB20612:
	add	r1, sp, #288
	strh	r3, [r1]	@ movhi
.LVL10147:
.LBE20612:
.LBE20623:
.LBB20624:
.LBB20625:
	add	r1, sp, #308
	strh	r3, [r1]	@ movhi
.LBE20625:
.LBE20624:
.LBB20627:
.LBB20620:
	add	r1, sp, #312
	strh	r2, [r1]	@ movhi
.LBE20620:
.LBE20627:
.LBB20628:
.LBB20629:
	add	r1, sp, #372
	strh	r2, [r1, #2]	@ movhi
.LBE20629:
.LBE20628:
.LBB20632:
.LBB20633:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE20633:
.LBE20632:
.LBB20635:
.LBB20636:
	add	r2, sp, #328
	strh	r3, [r2]	@ movhi
.LBE20636:
.LBE20635:
.LBB20638:
.LBB20639:
	mov	r3, #5
	add	r2, sp, #300
	strh	r3, [r2]	@ movhi
.LBE20639:
.LBE20638:
.LBB20641:
.LBB20642:
	ldr	r3, [sp, #336]
.LBE20642:
.LBE20641:
.LBB20645:
	mov	r4, #0
.LBE20645:
.LBB20646:
.LBB20643:
	bic	r3, r3, #16449536
	bic	r3, r3, #53248
	orr	r3, r3, #270336
	str	r3, [sp, #336]
.LBE20643:
.LBE20646:
.LBB20647:
.LBB20648:
	ldr	r3, [sp, #376]
.LBE20648:
.LBE20647:
.LBB20651:
.LBB20630:
	add	r1, r1, #2
.LBE20630:
.LBE20651:
.LBB20652:
.LBB20649:
	bic	r3, r3, #16646144
	bic	r3, r3, #61440
	orr	r3, r3, #65536
	str	r3, [sp, #376]
.LBE20649:
.LBE20652:
.LBB20653:
.LBB20654:
	ldr	r3, [sp, #356]
	and	r3, r3, #-16777216
	orr	r3, r3, #25088
	str	r3, [sp, #356]
.LBE20654:
.LBE20653:
.LBB20656:
.LBB20657:
	ldr	r3, .L10251+32
	str	r3, [sp, #340]
.LBE20657:
.LBE20656:
.LBB20659:
.LBB20660:
	str	r3, [sp, #348]
.LBE20660:
.LBE20659:
.LBB20662:
.LBB20605:
	ldr	r3, .L10251+36
	str	r3, [sp, #272]
.LVL10148:
.LBE20605:
.LBE20662:
.LBB20663:
.LBB20608:
	ldr	r3, .L10251+40
	str	r3, [sp, #280]
.LVL10149:
.LBE20608:
.LBE20663:
.LBB20664:
.LBI20664:
.LBB20665:
	ldr	r3, [r8, #2284]
	str	r3, [sp, #284]
.LVL10150:
.LBE20665:
.LBE20664:
.LBB20666:
.LBI20613:
.LBB20616:
.LBE20616:
.LBE20666:
.LBB20667:
.LBI20638:
.LBB20640:
.LBE20640:
.LBE20667:
.LBB20668:
.LBI20624:
.LBB20626:
.LBE20626:
.LBE20668:
.LBB20669:
.LBI20669:
.LBB20670:
	ldr	r3, [r8, #2288]
	str	r3, [sp, #304]
.LVL10151:
.LBE20670:
.LBE20669:
.LBB20671:
.LBI20618:
.LBB20621:
.LBE20621:
.LBE20671:
.LBB20672:
.LBI20632:
.LBB20634:
.LBE20634:
.LBE20672:
.LBB20673:
.LBI20635:
.LBB20637:
.LBE20637:
.LBE20673:
.LBB20674:
.LBI20674:
.LBB20675:
.LBE20675:
.LBE20674:
.LBB20677:
.LBI20656:
.LBB20658:
.LBE20658:
.LBE20677:
.LBB20678:
.LBI20659:
.LBB20661:
.LBE20661:
.LBE20678:
.LBB20679:
.LBI20641:
.LBB20644:
.LBE20644:
.LBE20679:
.LBB20680:
.LBI20680:
.LBB20681:
.LBE20681:
.LBE20680:
.LBB20683:
.LBI20653:
.LBB20655:
.LBE20655:
.LBE20683:
.LBB20684:
.LBI20684:
.LBB20685:
.LBE20685:
.LBE20684:
.LBB20687:
.LBB20676:
	ldr	r3, .L10251+44
	str	r3, [sp, #332]
.LBE20676:
.LBE20687:
.LBB20688:
.LBB20682:
	add	r3, r3, #3552
	add	r3, r3, #4
	str	r3, [sp, #352]
.LBE20682:
.LBE20688:
.LBB20689:
.LBB20686:
	ldr	r3, .L10251+48
	str	r3, [sp, #360]
.LVL10152:
.LBE20686:
.LBE20689:
.LBB20690:
.LBI20690:
.LBB20691:
.LBE20691:
.LBE20690:
.LBB20693:
.LBI20693:
.LBB20694:
	ldr	r3, [r8, #2292]
	str	r3, [sp, #364]
.LVL10153:
.LBE20694:
.LBE20693:
.LBB20695:
.LBI20695:
.LBB20696:
.LBE20696:
.LBE20695:
.LBB20698:
.LBI20628:
.LBB20631:
.LBE20631:
.LBE20698:
.LBB20699:
.LBI20647:
.LBB20650:
.LBE20650:
.LBE20699:
.LBB20700:
.LBB20692:
	ldr	r3, .L10251+52
	str	r3, [sp, #370]	@ unaligned
.LBE20692:
.LBE20700:
.LBB20701:
.LBB20697:
	ldr	r3, .L10251+12
	str	r3, [sp, #380]
.LVL10154:
.LBE20697:
.LBE20701:
.LBB20702:
.L9976:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10155:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10156:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10157:
	bne	.L9976
.LBE20702:
	mov	r1, #1
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10158:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9977
.LVL10159:
.LBB20703:
.LBI20703:
.LBB20704:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9977
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10246
.LVL10160:
.L9977:
.LBE20704:
.LBE20703:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10161:
.L9978:
	mov	r0, #3
	ldrb	r1, [r8, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10162:
.LBB20705:
	mov	r4, #0
.LVL10163:
.L9979:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10164:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10165:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10166:
	bne	.L9979
	b	.L9990
.LVL10167:
.L10241:
.LBE20705:
.LBE20588:
.LBE20587:
.LBB20708:
.LBB20171:
.LBB20147:
.LBI20147:
.LBB20148:
.LBE20148:
.LBE20147:
.LBB20150:
.LBB20151:
	ldr	r3, [sp, #296]
.LVL10168:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #296]
.LVL10169:
.LBE20151:
.LBE20150:
.LBB20153:
.LBB20154:
	ldr	r3, .L10251+12
	str	r3, [sp, #280]
.LBE20154:
.LBE20153:
.LBB20156:
.LBB20157:
	str	r3, [sp, #300]
.LBE20157:
.LBE20156:
.LBB20159:
.LBB20149:
	ldr	r3, .L10251+56
	str	r3, [sp, #272]
.LVL10170:
.LBE20149:
.LBE20159:
.LBB20160:
.LBI20153:
.LBB20155:
.LBE20155:
.LBE20160:
.LBB20161:
.LBI20161:
.LBB20162:
.LBE20162:
.LBE20161:
.LBB20164:
.LBI20150:
.LBB20152:
.LBE20152:
.LBE20164:
.LBB20165:
.LBI20156:
.LBB20158:
.LBE20158:
.LBE20165:
.LBB20166:
.LBB20163:
	ldr	r3, .L10251+60
	str	r3, [sp, #292]
	b	.L9948
.LVL10171:
.L10242:
.LBE20163:
.LBE20166:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10172:
	b	.L9953
.LVL10173:
.L10238:
.LBE20171:
.LBE20708:
	bl	drawHologramBatch
.LVL10174:
	b	.L9932
.LVL10175:
.L10237:
	bl	drawTexScrollBatch
.LVL10176:
	b	.L9932
.LVL10177:
.L10231:
.LBB20709:
.LBB20400:
.LBB20395:
.LBB20391:
.LBB20385:
.LBB20378:
.LBB20372:
.LBB20367:
.LBB20362:
	mov	r0, #121
	mov	fp, #1
	b	.L9907
.LVL10178:
.L10200:
.LBE20362:
.LBE20367:
.LBE20372:
.LBE20378:
.LBE20385:
.LBE20391:
.LBE20395:
.LBE20400:
.LBE20709:
.LBB20710:
.LBB20271:
.LBB20270:
.LBB20231:
.LBB20229:
	cmp	r3, #255
.LBB20226:
.LBB20221:
.LBB20216:
.LBB20213:
	movne	r5, #255
.LBE20213:
.LBE20216:
.LBE20221:
.LBE20226:
	bne	.L10030
.LVL10179:
.L10006:
.LBB20227:
.LBB20222:
.LBB20217:
.LBB20214:
	mov	r3, #-16777216
	b	.L10031
.LVL10180:
.L10199:
.LBE20214:
.LBE20217:
.LBE20222:
.LBE20227:
	cmp	r3, #0
	bne	.L10030
.LVL10181:
.L10004:
.LBB20228:
.LBB20223:
.LBB20218:
.LBB20215:
	mov	r3, #0
	b	.L10031
.LVL10182:
.L10227:
.LBE20215:
.LBE20218:
.LBE20223:
.LBE20228:
.LBE20229:
.LBE20231:
.LBE20270:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10183:
	b	.L10010
.LVL10184:
.L9971:
.LBE20271:
.LBE20710:
.LBB20711:
.LBB20706:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9972
.LVL10185:
.L9973:
.LBE20706:
.LBE20711:
.LBB20712:
.LBB20457:
.LBB20456:
	mov	r3, #0
	b	.L9974
.LVL10186:
.L9887:
.LBE20456:
.LBE20457:
.LBE20712:
.LBB20713:
.LBB20401:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	movne	r1, #1
	strne	r1, [sp, #76]
	bne	.L9889
	b	.L9885
.LVL10187:
.L10037:
.LBB20396:
	mov	r1, #1
	b	.L9888
.LVL10188:
.L9992:
.LBE20396:
.LBE20401:
.LBE20713:
.LBB20714:
	cmp	r3, #0
	beq	.L10012
.LVL10189:
	cmp	r3, #2
	bne	.L10014
.LVL10190:
.L10013:
	add	r3, r10, #15808
	add	r3, r3, #56
	subs	r3, r7, r3
	movne	r3, #1
.L10015:
.LVL10191:
.LBB20715:
.LBI20715:
.LBB20716:
	ldr	r2, [r7, #12]
.LBE20716:
.LBE20715:
	ldrb	r5, [fp, #3772]	@ zero_extendqisi2
.LBB20719:
.LBB20717:
	rsb	r3, r3, #0
.LVL10192:
	and	r3, r3, #6
.LVL10193:
	bic	r2, r2, #6
	orr	r3, r2, r3
.LBE20717:
.LBE20719:
	cmp	r5, #0
.LBB20720:
.LBB20718:
	str	r3, [r7, #12]
.LVL10194:
.LBE20718:
.LBE20720:
	beq	.L10016
	ldr	r2, [fp, #3768]
	ldr	r3, [fp, #424]
	cmp	r2, r3
	beq	.L10017
.LVL10195:
.LBB20721:
	ldr	r3, .L10251+64
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10247
.L10018:
.LBE20721:
	ldr	r0, [fp, #424]
	bl	C3D_BindProgram
.LVL10196:
.L10016:
	mov	r4, r5
.L10017:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	sub	r3, r3, #12
	cmp	r3, #1
	bls	.L10019
.L10021:
	mov	r6, #1
.L10020:
.LVL10197:
.LBB20722:
	mov	r5, #0
.LBB20723:
	add	r7, r10, #20992
	add	r7, r7, #124
.LVL10198:
.L10027:
.LBE20723:
	cmp	r6, #1
	beq	.L10022
.LBB20724:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10199:
	ldrb	r2, [r7, r5]	@ zero_extendqisi2
	mov	r1, #1
	cmp	r2, #0
	movne	r2, #1
	lslne	r2, r2, r5
	cmp	r5, #0
	ldrbeq	r3, [r8, #639]	@ zero_extendqisi2
	mov	r0, #0
	orreq	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10200:
.L10022:
.LBE20724:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3644]
	cmp	r3, #0
	beq	.L10025
.LVL10201:
.LBB20725:
.LBI20725:
.LBB20726:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10025
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10248
.LVL10202:
.L10025:
.LBE20726:
.LBE20725:
	mov	r0, r10
	ldr	r3, [sp, #64]
	ldr	r2, [fp, #3608]
	bl	drawWithTexture
.LVL10203:
.L10026:
	add	r5, r5, #1
.LVL10204:
	cmp	r6, r5
	bne	.L10027
.LBE20722:
	cmp	r6, #1
	beq	.L10028
	mov	r5, #0
.LVL10205:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10206:
.LBB20727:
.LBI20727:
.LBB20728:
	mov	r1, #1
	ldrb	r2, [r8, #638]	@ zero_extendqisi2
	ldrb	r3, [r8, #637]	@ zero_extendqisi2
	lsl	r2, r2, #2
	orr	r2, r2, r3, lsl r1
	ldrb	r3, [r8, #636]	@ zero_extendqisi2
	mov	r0, r5
	orr	r2, r2, r3
	ldrb	r3, [r8, #639]	@ zero_extendqisi2
	orr	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10207:
.L10028:
.LBE20728:
.LBE20727:
	cmp	r4, #0
	beq	.L9932
	ldr	r0, [fp, #3768]
	bl	C3D_BindProgram
.LVL10208:
	b	.L9932
.LVL10209:
.L10248:
.LBB20729:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10210:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawBothEyes
.LVL10211:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L10026
.LVL10212:
.L10019:
.LBE20729:
	ldrb	r3, [r8, #1624]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10021
	ldrb	r3, [r8, #1625]	@ zero_extendqisi2
	cmp	r3, #0
	moveq	r6, #3
	movne	r6, #1
	b	.L10020
.LVL10213:
.L10012:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10013
.LVL10214:
.L10014:
	mov	r3, #0
	b	.L10015
.LVL10215:
.L10247:
.LBB20730:
	mov	r2, #1
	ldr	r0, .L10251+68
	strb	r2, [r3]
	bl	logWarn
.LVL10216:
	b	.L10018
.LVL10217:
.L10226:
.LBE20730:
.LBE20714:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawMultiBatch
.LVL10218:
	b	.L9932
.LVL10219:
.L10245:
.LBB20731:
.LBB20586:
.LBB20505:
.LBI20505:
.LBB20506:
.LBE20506:
.LBE20505:
	mov	r3, #1
	mov	r1, #0
	mov	r2, r3
	mov	r0, r1
	str	r3, [sp, #4]
.LBB20508:
.LBB20507:
	str	r5, [sp, #272]
.LVL10220:
.LBE20507:
.LBE20508:
	bl	C3D_AlphaBlend
.LVL10221:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10222:
	b	.L9985
.L10244:
.LBB20509:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBB20510:
.LBB20511:
	mov	r2, #8
.LBE20511:
.LBE20510:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
.LBB20514:
.LBB20515:
	mov	r4, #1
.LBE20515:
.LBE20514:
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB20518:
.LBB20519:
	ldr	r1, [r6, #12]
.LBE20519:
.LBE20518:
	lsrne	r3, r3, #5
.LVL10223:
.LBB20521:
.LBI20518:
.LBB20520:
	rsb	r3, r3, #0
.LVL10224:
	bic	r1, r1, #6
	and	r3, r3, #6
.LVL10225:
	orr	r3, r1, r3
	str	r3, [r6, #12]
.LVL10226:
.LBE20520:
.LBE20521:
.LBB20522:
.LBI20522:
.LBB20523:
.LBE20523:
.LBE20522:
.LBB20525:
.LBI20514:
.LBB20516:
.LBE20516:
.LBE20525:
	ldrb	r3, [r8, #2412]	@ zero_extendqisi2
	lsl	r3, r3, r2
	orr	r3, r3, #-16777216
.LBB20526:
.LBB20527:
	str	r3, [sp, #324]
.LBE20527:
.LBE20526:
.LBB20529:
.LBB20524:
	ldr	r3, .L10251+72
	str	r3, [sp, #272]
.LBE20524:
.LBE20529:
.LBB20530:
.LBB20517:
	add	r3, sp, #280
	strh	r4, [r3]	@ movhi
.LVL10227:
.LBE20517:
.LBE20530:
.LBB20531:
.LBI20531:
.LBB20532:
.LBE20532:
.LBE20531:
.LBB20535:
.LBB20512:
	add	r3, sp, #300
	strh	r2, [r3]	@ movhi
.LBE20512:
.LBE20535:
.LBB20536:
.LBB20537:
	add	r3, sp, #320
	strh	r2, [r3]	@ movhi
.LBE20537:
.LBE20536:
.LBB20539:
.LBB20533:
	ldr	r3, .L10251+76
.LBE20533:
.LBE20539:
.LBB20540:
.LBB20541:
	add	r2, sp, #292
.LBE20541:
.LBE20540:
.LBB20543:
.LBB20534:
	str	r3, [sp, #284]
.LVL10228:
.LBE20534:
.LBE20543:
.LBB20544:
.LBI20540:
.LBB20542:
	ldr	r3, .L10251+80
	strh	r3, [r2]	@ movhi
.LVL10229:
.LBE20542:
.LBE20544:
.LBB20545:
.LBI20510:
.LBB20513:
.LBE20513:
.LBE20545:
.LBB20546:
.LBI20546:
.LBB20547:
	ldr	r3, .L10251+84
.LBE20547:
.LBE20546:
.LBB20549:
.LBB20550:
	add	r2, sp, #312
.LVL10230:
.LBE20550:
.LBE20549:
.LBB20552:
.LBB20548:
	str	r3, [sp, #304]
.LVL10231:
.LBE20548:
.LBE20552:
.LBB20553:
.LBI20549:
.LBB20551:
	ldr	r3, .L10251+88
	strh	r3, [r2]	@ movhi
.LVL10232:
.LBE20551:
.LBE20553:
.LBB20554:
.LBI20536:
.LBB20538:
.LBE20538:
.LBE20554:
.LBB20555:
.LBI20526:
.LBB20528:
.LBE20528:
.LBE20555:
.LBB20556:
.LBI20556:
.LBB20557:
	ldr	r3, .L10251+4
	str	r3, [sp, #332]
.LVL10233:
.LBE20557:
.LBE20556:
.LBB20558:
.LBI20558:
.LBB20559:
	ldr	r3, .L10251+12
	str	r3, [sp, #340]
.LVL10234:
.LBE20559:
.LBE20558:
	ldr	r3, [sp, #100]
	ldr	r0, [r3, #536]
	bl	C3D_BindProgram
.LVL10235:
	add	r3, r8, #2400
.LBB20560:
.LBB20561:
	mov	lr, #1065353216
.LBE20561:
.LBE20560:
	vldr.32	s15, [r3, #8]
.LBB20572:
.LBB20566:
	vldr.32	s13, .L10251
.LBE20566:
.LBE20572:
	vldr.32	s14, [r3, #4]
.LVL10236:
	ldr	r3, [sp, #100]
.LBB20573:
.LBB20567:
	ldr	r2, .L10251+20
.LBE20567:
.LBE20573:
	add	ip, r3, #540
	ldrsb	r3, [ip]
.LVL10237:
.LBB20574:
.LBI20560:
.LBB20568:
.LBB20562:
.LBI20562:
.LBB20563:
	ldr	r1, .L10251+16
.LBE20563:
.LBE20562:
.LBE20568:
.LBE20574:
	ldrsb	ip, [ip, #1]
.LBB20575:
.LBB20569:
.LBB20565:
.LBB20564:
	strb	r4, [r1, r3]
.LVL10238:
.LBE20564:
.LBE20565:
.LBE20569:
.LBE20575:
	mov	r0, #0
.LBB20576:
.LBB20570:
	add	r3, r2, r3, lsl #4
.LVL10239:
.LBE20570:
.LBE20576:
.LBB20577:
.LBB20578:
.LBB20579:
.LBB20580:
	strb	r4, [r1, ip]
.LBE20580:
.LBE20579:
	add	ip, r2, ip, lsl #4
.LBE20578:
.LBE20577:
	mov	r1, r6
.LBB20584:
.LBB20571:
	vstr.32	s14, [r3, #4]
	vstr.32	s13, [r3]
	str	lr, [r3, #12]	@ float
	str	lr, [r3, #8]	@ float
.LVL10240:
.LBE20571:
.LBE20584:
.LBB20585:
.LBI20577:
.LBB20583:
.LBB20582:
.LBI20579:
.LBB20581:
.LBE20581:
.LBE20582:
	vstr.32	s15, [ip, #4]
	vstr.32	s13, [ip]
	str	lr, [ip, #12]	@ float
	str	lr, [ip, #8]	@ float
.LVL10241:
.LBE20583:
.LBE20585:
	bl	C3D_TexBind
.LVL10242:
	mov	r1, r6
	mov	r0, r4
	bl	C3D_TexBind
.LVL10243:
	mov	r1, r6
	mov	r0, #2
	bl	C3D_TexBind
.LVL10244:
	b	.L9985
.LVL10245:
.L10243:
.LBE20509:
.LBE20586:
.LBE20731:
.LBB20732:
.LBB20458:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10246:
	b	.L9968
.LVL10247:
.L10246:
.LBE20458:
.LBE20732:
.LBB20733:
.LBB20707:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10248:
	b	.L9978
.LVL10249:
.L10036:
.LBE20707:
.LBE20733:
.LBB20734:
.LBB20402:
	mov	r1, #0
	b	.L9888
.LVL10250:
.L9916:
.LBB20397:
.LBB20392:
.LBB20386:
.LBB20379:
	ldr	r3, .L10251+92
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
	b	.L9914
.L10252:
	.align	2
.L10251:
	.word	0
	.word	983055
	.word	196612
	.word	65537
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	917571
	.word	__C3D_Context
	.word	131074
	.word	196835
	.word	65541
	.word	16711935
	.word	131076
	.word	983042
	.word	196611
	.word	6226015
	.word	logged_.112
	.word	.LC308
	.word	196836
	.word	-16776961
	.word	4069
	.word	-65536
	.word	4067
	.word	.LC303
.LBE20379:
.LBE20386:
.LBE20392:
.LBE20397:
.LBE20402:
.LBE20734:
.LFE442:
	.size	flushBatch, .-flushBatch
presentBottom:
.LVL18152:
.LFB1053:
	@ args = 0, pretend = 0, frame = 72
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10}
	add	r5, r0, #12288
	ldr	r10, [r5, #440]
	sub	sp, sp, #84
	cmp	r10, #0
	beq	.L17841
	ldrb	r4, [r5, #3560]	@ zero_extendqisi2
	cmp	r4, #0
	beq	.L17961
.LVL18153:
.L17841:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL18154:
.L17961:
	str	r2, [sp, #8]
.LBB30275:
.LBB30276:
	ldrb	r2, [r5, #3204]	@ zero_extendqisi2
.LVL18155:
	mov	r9, r1
	cmp	r2, #0
	mov	r6, r0
.LBE30276:
.LBE30275:
.LVL18156:
.LBB30325:
.LBI30275:
.LBB30319:
	beq	.L17843
.LVL18157:
	ldr	r0, [r5, #3324]
.LVL18158:
	cmp	r0, #0
	strbeq	r0, [r5, #3204]
	beq	.L17843
	ldr	fp, [r0, #-16]
.LVL18159:
.LBE30319:
.LBE30325:
	vldr.32	s7, [r1, #4]	@ int
.LBB30326:
.LBB30320:
.LBB30277:
	cmp	fp, #0
.LBE30277:
.LBE30320:
.LBE30326:
	vldr.32	s6, [r1, #8]	@ int
.LBB30327:
.LBB30321:
	strb	r4, [r5, #3204]
.LBB30279:
.LVL18160:
	ble	.L17843
.LBE30279:
	vldr.32	s11, .L17969
	vldr.32	s18, .L17969+4
	vmov.f32	s8, s11
	vmov.f32	s10, s18
	add	r0, r0, #20
	add	r8, sp, #64
	add	r7, sp, #48
.LVL18161:
.L17845:
.LBB30280:
.LBB30278:
	add	r1, r0, #16
	stm	sp, {r7, r8}
	add	r3, sp, #44
	add	r2, sp, #40
	bl	recOpBounds
.LVL18162:
	vldr.32	s12, [sp, #40]
.LVL18163:
	vldr.32	s13, [sp, #44]
	vcmpe.f32	s12, s10
	vldr.32	s14, [sp, #48]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s18
	vldr.32	s15, [sp, #64]
	vmovle.f32	s10, s12
.LVL18164:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s8, s14
	vmovle.f32	s18, s13
.LVL18165:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s15
	vmovle.f32	s8, s14
.LVL18166:
	vmrs	APSR_nzcv, FPSCR
.LBE30278:
	add	r4, r4, #1
.LVL18167:
	vmovle.f32	s11, s15
.LVL18168:
	cmp	fp, r4
	add	r0, r0, #72
	bne	.L17845
.LBE30280:
.LVL18169:
	vldr.32	s13, .L17969+8
	vcmpe.f32	s10, #0
	vcvt.f32.s32	s15, s7
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s18, s13
	vcvt.f32.s32	s14, s6
	vmovle.f32	s10, s13
.LVL18170:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s8
	vmovle.f32	s18, s13
.LVL18171:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s11
	vmovle.f32	s8, s15
.LVL18172:
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s11, s14
.LVL18173:
	vcmpe.f32	s18, s11
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s10, s8
	movge	r2, #1
	movlt	r2, #0
	vmrs	APSR_nzcv, FPSCR
	orrge	r2, r2, #1
	cmp	r2, #0
	bne	.L17843
.LVL18174:
	vsub.f32	s14, s8, s10
	vldr.32	s13, .L17969+12
	vcmpe.f32	s14, s13
	vmrs	APSR_nzcv, FPSCR
	ble	.L17954
	vldr.32	s13, .L17969+44
	vdiv.f32	s16, s13, s14
.LVL18175:
.L17853:
	vsub.f32	s11, s11, s18
.LVL18176:
	vldr.32	s14, .L17969+48
	vmul.f32	s13, s11, s16
	vcmpe.f32	s13, s14
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s19, s13
	vdivgt.f32	s16, s14, s11
.LVL18177:
	vmulgt.f32	s19, s11, s16
.L17855:
	vldr.32	s13, .L17969+44
	vmov.f32	s0, s13
	vldr.32	s14, .L17969+40
	vmls.f32	s0, s15, s16
	vmul.f32	s0, s0, s14
	vstr.32	s8, [sp, #12]	@ int
	vstr.32	s10, [sp, #8]	@ int
.LVL18178:
	vstr.32	s13, [sp, #16]	@ int
	bl	floorf
.LVL18179:
	vldr.32	s10, [sp, #8]	@ int
	vmul.f32	s14, s10, s16
	vadd.f32	s15, s0, s14
	vcmpe.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s17, s0
.LVL18180:
	vldr.32	s8, [sp, #12]	@ int
	bmi	.L17857
	vmov.f32	s15, s0
	vldr.32	s13, [sp, #16]	@ int
	vmla.f32	s15, s8, s16
	vcmpe.f32	s15, s13
	vmrs	APSR_nzcv, FPSCR
	bgt	.L17857
.LVL18181:
.L17858:
	vmul.f32	s0, s18, s16
	bl	floorf
.LVL18182:
	ldrb	r9, [r5, #3480]	@ zero_extendqisi2
.LVL18183:
	vmov.f32	s18, s0
.LVL18184:
	cmp	r9, #0
	vldr.32	s15, .L17969+48
	bne	.L17962
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L17969+40
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL18185:
.LBB30281:
.LBB30282:
	mov	r2, #1
	mov	r3, #2
.LBE30282:
.LBE30281:
	add	r1, r5, #3488
	vstr.32	s0, [r1]
.LBB30285:
.LBB30283:
	mov	r0, r6
	strb	r2, [r5, #3480]
	strb	r9, [r5, #2932]
	strb	r3, [r5, #2956]
.LBE30283:
.LBE30285:
	vsub.f32	s18, s0, s18
.LVL18186:
.LBB30286:
.LBI30281:
.LBB30284:
	bl	applyBottomBacklight
.LVL18187:
.LBE30284:
.LBE30286:
	ldr	r10, [r5, #440]
.L17902:
	ldr	r2, [r5, #3500]
	sub	r1, r2, #1
	cmp	r1, #59
	bhi	.L17862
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
.L17862:
	mov	r2, #18
	mov	r3, #0
	str	r2, [r5, #3484]
	ldr	r2, [r5, #3492]
	str	r3, [r5, #3500]
	add	r2, r2, #1
	str	r2, [r5, #3492]
.LVL18188:
.LBB30287:
.LBI30287:
.LBB30288:
	mov	r1, #3
	mov	r2, #255
	add	r0, r10, #8
	bl	C3D_FrameBufClear
.LVL18189:
.LBE30288:
.LBE30287:
.LBB30289:
.LBI30289:
.LBB30290:
	add	r3, r6, #16384
	str	r3, [sp, #8]
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L17864
.LVL18190:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18191:
.L17864:
.LBE30290:
.LBE30289:
	mov	r0, r6
	bl	copyState
.LVL18192:
	mov	r0, r6
	bl	screenProjection
.LVL18193:
	mov	r9, #1
	mov	r3, #7
	mov	r1, #0
	mov	r2, #6
	mov	r0, r1
	str	r3, [sp, #4]
	str	r9, [sp]
	bl	C3D_AlphaBlend
.LVL18194:
	mov	r1, #0
	mov	r10, r1
.LBB30291:
	mov	fp, r10
.LVL18195:
.LBE30291:
	add	r3, r6, #20480
	ldrb	ip, [r3, #1616]	@ zero_extendqisi2
	add	r2, r6, #24576
	add	r0, r6, #28672
	str	ip, [sp, #24]
.LVL18196:
	ldrb	ip, [r2, #1464]	@ zero_extendqisi2
	strb	r1, [r3, #1616]
	strb	r1, [r2, #1464]
	str	r1, [r0, #544]
	ldr	r1, [sp, #8]
	str	ip, [sp, #28]
.LVL18197:
	strb	r9, [r1, #3416]
.LBB30307:
.LVL18198:
	str	r3, [sp, #32]
	str	r2, [sp, #36]
.LVL18199:
.L17876:
.LBB30292:
	mov	r0, r7
	mov	r1, r8
	ldr	r2, [r5, #3324]
	add	r9, r2, r10
.LVL18200:
.LBB30293:
	add	r3, r9, #20
	add	ip, r9, #36
.LVL18201:
.L17865:
	vldmia.32	r3!, {s14}
	vmov.f32	s15, s17
	vmla.f32	s15, s16, s14
	vstmia.32	r0!, {s15}
	vmov.f32	s15, s18
	vldr.32	s14, [r3, #12]
	vmla.f32	s15, s16, s14
	cmp	r3, ip
	vstmia.32	r1!, {s15}
	bne	.L17865
.LBE30293:
.LVL18202:
.LBB30294:
.LBI30294:
.LBB30295:
	vldr.32	s14, [r9, #20]
	vldr.32	s15, [r9, #32]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17866
	vldr.32	s14, [r9, #24]
	vldr.32	s15, [r9, #28]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17866
	vldr.32	s14, [r9, #36]
	vldr.32	s15, [r9, #40]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17866
	vldr.32	s14, [r9, #44]
	vldr.32	s15, [r9, #48]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17866
.LVL18203:
.LBE30295:
.LBE30294:
.LBB30296:
	vldr.32	s14, [sp, #64]
	vldr.32	s15, [sp, #52]
	vldr.32	s13, [sp, #76]
	vldr.32	s0, [sp, #48]
	vsub.f32	s20, s13, s14
	vsub.f32	s19, s15, s0
.LVL18204:
	vstr.32	s14, [sp, #12]	@ int
	bl	roundf
.LVL18205:
	vstr.32	s0, [sp, #20]	@ int
.LVL18206:
	vldr.32	s0, [sp, #12]
	bl	roundf
.LVL18207:
	vstr.32	s0, [sp, #16]	@ int
.LVL18208:
	vmov.f32	s0, s19
	bl	roundf
.LVL18209:
	vmov.f32	s15, s0
	vsub.f32	s13, s19, s15
	vldr.32	s21, .L17969+16
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s15, s19
	vmov.f32	s0, s20
	vstr.32	s15, [sp, #12]	@ int
.LVL18210:
	bl	roundf
.LVL18211:
	vsub.f32	s13, s20, s0
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s12, [sp, #20]	@ int
	vldr.32	s14, [sp, #16]	@ int
	vldr.32	s15, [sp, #12]	@ int
	vmovle.f32	s0, s20
.LVL18212:
	vadd.f32	s15, s12, s15
	vstr.32	s14, [sp, #68]
	vstr.32	s14, [sp, #64]
	vadd.f32	s14, s14, s0
	vstr.32	s12, [sp, #60]
	b	.L17970
.L17971:
	.align	2
.L17969:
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
.L17970:
	vstr.32	s12, [sp, #48]
	vstr.32	s15, [sp, #56]
	vstr.32	s15, [sp, #52]
	vstr.32	s14, [sp, #76]
	vstr.32	s14, [sp, #72]
.LVL18213:
.L17866:
.LBE30296:
	ldr	r1, [r9]
	cmp	r1, #-2147483648
	beq	.L17963
.LVL18214:
.LBB30297:
.LBI30297:
.LBB30298:
.LBE30298:
.LBE30297:
	ldr	r3, .L17969+20
.LBB30300:
.LBB30299:
	sub	r0, r1, #-2147483647
.LBE30299:
.LBE30300:
	cmp	r0, r3
	bls	.L17964
	cmp	r1, #0
	blt	.L17872
	add	r0, r6, #728
	bl	CtrTextures_acquire
.LVL18215:
	mov	r1, r0
.LVL18216:
.L17873:
	cmp	r1, #0
	beq	.L17870
	vldr.32	s15, [sp, #48]
	vldr.32	s14, [sp, #52]
	vsub.f32	s14, s14, s15
	vldr.32	s2, [r9, #12]
	vcmp.f32	s14, #0
	vldr.32	s0, [r9, #4]
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s15, s2, s0
	vdivne.f32	s15, s15, s14
.LVL18217:
	vldr.32	s14, .L17969+24
	vabs.f32	s15, s15
.LVL18218:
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
.LVL18219:
	cmp	r0, r3
	beq	.L17875
	mov	r0, r6
	str	r1, [sp, #12]
	str	r3, [sp, #16]
	bl	flushBatch
.LVL18220:
	ldr	r2, [sp, #8]
	ldr	r3, [sp, #16]
	ldr	r1, [sp, #12]
	strb	r3, [r2, #3416]
	vldr.32	s0, [r9, #4]
	vldr.32	s2, [r9, #12]
.LVL18221:
.L17875:
	add	r2, r9, #52
	vldr.32	s3, [r9, #16]
	vldr.32	s1, [r9, #8]
	mov	r3, r8
	str	r2, [sp]
	mov	r0, r6
	mov	r2, r7
	bl	emitPageTiles
.LVL18222:
.L17870:
.LBE30292:
	add	fp, fp, #1
.LVL18223:
	cmp	r4, fp
	add	r10, r10, #72
	bne	.L17876
.LBE30307:
	ldr	r3, [sp, #32]
	ldr	r2, [sp, #36]
	mov	r0, r6
	str	r3, [sp, #16]
	str	r2, [sp, #12]
	bl	flushBatch
.LVL18224:
	mov	r1, #0
	ldr	r3, [sp, #8]
	ldr	r2, [sp, #24]
	strb	r1, [r3, #3416]
	ldr	r3, [sp, #16]
	strb	r2, [r3, #1616]
	ldr	r3, [sp, #28]
	ldr	r2, [sp, #12]
	strb	r3, [r2, #1464]
.LBE30321:
.LBE30327:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
.LVL18225:
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL18226:
.L17843:
.LBB30328:
.LBB30322:
	ldr	r2, [r5, #3500]
	cmp	r2, #60
	addle	r2, r2, #1
	strle	r2, [r5, #3500]
	ldrb	r2, [r5, #3480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17848
	ldrb	r2, [r5, #469]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17849
	add	r0, r6, #15232
	ldr	r1, [r6, #112]
	add	r0, r0, #32
	bl	CtrDlglinger_noHold
.LVL18227:
	cmp	r0, #0
	beq	.L17959
	ldr	r3, [r5, #3484]
	sub	r3, r3, #1
	cmp	r3, #0
	str	r3, [r5, #3484]
	ldrgt	r3, [r5, #3496]
	addgt	r3, r3, #1
	strgt	r3, [r5, #3496]
.LVL18228:
	bgt	.L17841
.LVL18229:
.L17959:
.LBB30308:
.LBB30309:
	ldr	r10, [r5, #440]
.L17849:
.LBE30309:
.LBE30308:
.LVL18230:
.LBB30317:
.LBI30308:
.LBB30316:
	mov	r3, #0
.LBB30310:
.LBB30311:
	mov	r2, #255
.LBE30311:
.LBE30310:
	strb	r3, [r5, #3480]
	strb	r3, [r5, #2932]
	strb	r3, [r5, #2956]
.LVL18231:
.LBB30313:
.LBI30310:
.LBB30312:
	mov	r1, #3
	add	r0, r10, #8
	bl	C3D_FrameBufClear
.LVL18232:
.LBE30312:
.LBE30313:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	sub	r3, r3, #1
	cmp	r3, #1
	bhi	.L17852
.LVL18233:
.LBB30314:
.LBI30314:
.LBB30315:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L17852
.LVL18234:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18235:
.L17852:
.LBE30315:
.LBE30314:
	mov	r0, r6
	bl	applyBottomBacklight
.LVL18236:
.LBE30316:
.LBE30317:
.L17848:
.LBE30322:
.LBE30328:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L17841
.LBB30329:
.LBB30330:
	ldrb	r3, [r5, #2501]	@ zero_extendqisi2
.LBE30330:
.LBE30329:
	ldrb	r8, [r5, #2932]	@ zero_extendqisi2
.LVL18237:
.LBB30339:
.LBI30329:
.LBB30331:
	cmp	r3, #0
	beq	.L17965
	ldrb	r3, [r5, #2520]	@ zero_extendqisi2
.LBE30331:
.LBE30339:
	ldr	r7, [r9, #4]
.LBB30340:
.LBB30332:
	cmp	r3, #0
	add	r3, r6, #14784
.LBE30332:
.LBE30340:
	ldr	r4, [r9, #8]
.LBB30341:
.LBB30333:
	add	fp, r3, #8
.LVL18238:
	bne	.L17966
	cmp	r8, #0
	beq	.L17882
	add	r2, r6, #20480
	ldr	r2, [r2, #348]
	ldr	r1, [r5, #2952]
	sub	r2, r2, r1
	cmp	r2, #600
	bcc	.L17883
.L17882:
	vldr.32	s16, [r3, #8]
.LVL18239:
.L17881:
	vldr.32	s14, .L17969+28
	vldr.32	s11, [fp, #12]
	vldr.32	s17, [fp, #8]
	vldr.32	s15, .L17969+32
	vsub.f32	s13, s14, s16
	vldr.32	s12, [fp, #4]
	vadd.f32	s17, s17, s14
	vadd.f32	s15, s11, s15
	vadd.f32	s13, s13, s17
	vsub.f32	s15, s15, s12
	vldr.32	s1, .L17969+48
	vldr.32	s0, .L17969+44
	vsub.f32	s10, s12, s14
	vdiv.f32	s0, s0, s13
	vdiv.f32	s1, s1, s15
	vsub.f32	s16, s16, s14
.LVL18240:
	vstr.32	s10, [sp, #12]	@ int
.LVL18241:
	vadd.f32	s18, s11, s14
.LVL18242:
	bl	fminf
.LVL18243:
	vldr.32	s14, .L17969+36
.LVL18244:
	vcmpe.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s10, [sp, #12]	@ int
	bgt	.L17884
	vldr.32	s14, .L17969+40
	vcmpe.f32	s14, s0
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s14, s0
.L17884:
.LVL18245:
	cmp	r8, #0
	beq	.L17960
.LVL18246:
	add	r3, r5, #2928
	vldr.32	s15, [r3, #12]
	vcmpe.f32	s17, s15
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17960
	add	r10, r6, #15232
	vldr.32	s6, .L17969+44
	vldr.32	s7, [r10, #4]
	vdiv.f32	s12, s6, s7
	vadd.f32	s9, s12, s15
	vcmpe.f32	s16, s9
	vmrs	APSR_nzcv, FPSCR
	bgt	.L17885
	vldr.32	s13, [r10]
	vcmpe.f32	s18, s13
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17885
	vldr.32	s5, .L17969+48
	vdiv.f32	s11, s5, s7
	vadd.f32	s8, s11, s13
	vcmpe.f32	s10, s8
	vmrs	APSR_nzcv, FPSCR
	bgt	.L17885
.LVL18247:
	vcmpe.f32	s7, s14
	vmrs	APSR_nzcv, FPSCR
	ble	.L17887
	vdiv.f32	s12, s6, s14
	vdiv.f32	s11, s5, s14
	vstr.32	s14, [r10, #4]
.LVL18248:
	vadd.f32	s9, s15, s12
	vadd.f32	s8, s13, s11
.LVL18249:
.L17887:
	vcmpe.f32	s17, s9
	mov	r3, #45
	vmrs	APSR_nzcv, FPSCR
	str	r3, [r5, #2936]
.LVL18250:
	vsubgt.f32	s15, s17, s12
	addgt	r3, r5, #2928
	vstrgt.32	s15, [r3, #12]
.L17888:
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	addmi	r3, r5, #2928
	vmovmi.f32	s15, s16
	vstrmi.32	s16, [r3, #12]
.L17890:
	vcmpe.f32	s18, s8
	vmrs	APSR_nzcv, FPSCR
	vsubgt.f32	s13, s18, s11
	vstrgt.32	s13, [r10]
.LVL18251:
.L17892:
	vcmpe.f32	s10, s13
	vmrs	APSR_nzcv, FPSCR
	vstrmi.32	s10, [r10]
	vmovmi.f32	s13, s10
.L17894:
	vmov	s14, r7	@ int
.LVL18252:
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
.LVL18253:
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17908
	bl	floorf
.LVL18254:
	vmov.f32	s17, s0
.LVL18255:
.L17896:
	vcmpe.f32	s16, #0
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17909
	vmov.f32	s0, s16
	bl	floorf
.LVL18256:
.L17897:
.LBE30333:
.LBE30341:
.LBB30342:
.LBB30343:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
.LBE30343:
.LBE30342:
.LBB30346:
.LBB30334:
	add	r3, r5, #2928
	vstr.32	s17, [r3, #12]
	vstr.32	s0, [r10]
.LBE30334:
.LBE30346:
.LVL18257:
.LBB30347:
.LBI30342:
.LBB30344:
	beq	.L17899
.LVL18258:
.L17898:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18259:
.L17899:
.LBE30344:
.LBE30347:
	mov	r3, #0
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	cmp	r1, #0
	orrle	r8, r8, #1
.LVL18260:
	cmp	r8, #0
	beq	.L17841
.L17903:
	mov	r3, #1
	add	r2, r6, #15232
	lsl	r3, r3, r1
	vldr.32	s14, [r2, #4]
	vldr.32	s13, .L17972
	vmov	s15, r3	@ int
	vcmpe.f32	s14, s13
	vcvt.f32.s32	s15, s15
.LVL18261:
	add	r5, r5, #2928
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s14, s15, s14
.LVL18262:
	vldr.32	s0, [r5, #12]
	vldr.32	s5, .L17972+4
	vldr.32	s1, [r2]
	vldr.32	s3, .L17972+8
	vldr.32	s2, .L17972+12
	ldr	r2, .L17972+28
.LVL18263:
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
.LVL18264:
	b	.L17841
.LVL18265:
.L17857:
.LBB30348:
.LBB30323:
	vsub.f32	s10, s10, s8
	vldr.32	s15, .L17972+12
	vldr.32	s13, .L17972+16
	vmla.f32	s15, s10, s16
	vnmls.f32	s14, s15, s13
	vmov.f32	s0, s14
.LVL18266:
	bl	floorf
.LVL18267:
	vmov.f32	s17, s0
.LVL18268:
	b	.L17858
.LVL18269:
.L17964:
.LBB30318:
.LBB30306:
.LBB30301:
	ldr	r3, .L17972+32
	ldrb	r3, [r3]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L17870
	mov	r3, #1
	ldr	r2, .L17972+32
	ldr	r0, .L17972+36
	strb	r3, [r2]
	bl	logWarn
.LVL18270:
	b	.L17870
.L17872:
.LBE30301:
	sxth	r1, r1
	mov	r0, r6
	bl	surfaceSpritePage
.LVL18271:
	mov	r1, r0
	b	.L17873
.L17963:
.LVL18272:
.LBB30302:
.LBI30302:
.LBB30303:
	vldr.32	s3, .L17972+16
.LBE30303:
.LBE30302:
	add	r2, r9, #52
.LVL18273:
.LBB30305:
.LBB30304:
	add	r1, r6, #15808
	str	r2, [sp]
	mov	r3, r8
	mov	r2, r7
.LVL18274:
	mov	r0, r6
	vmov.f32	s2, s3
	vmov.f32	s1, s3
	vmov.f32	s0, s3
	add	r1, r1, #56
	bl	emitQuad
.LVL18275:
.LBE30304:
.LBE30305:
	b	.L17870
.LVL18276:
.L17962:
.LBE30306:
.LBE30318:
	add	r9, r5, #3488
	vldr.32	s14, [r9]
	vadd.f32	s13, s14, s19
	vcmpe.f32	s13, s15
	vmrs	APSR_nzcv, FPSCR
	ble	.L17967
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L17972+16
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL18277:
	vstr.32	s0, [r9]
	vsub.f32	s18, s0, s18
.LVL18278:
	b	.L17902
.LVL18279:
.L17954:
	vldr.32	s16, .L17972+16
	b	.L17853
.LVL18280:
.L17966:
.LBE30323:
.LBE30348:
.LBB30349:
.LBB30335:
	add	fp, r3, #28
.LVL18281:
	add	r3, r6, #20480
	ldr	r3, [r3, #348]
	str	r3, [r5, #2952]
	add	r3, r5, #2512
	vldr.32	s16, [r3, #12]
	b	.L17881
.LVL18282:
.L17967:
.LBE30335:
.LBE30349:
.LBB30350:
.LBB30324:
	vsub.f32	s18, s14, s0
.LVL18283:
	b	.L17902
.LVL18284:
.L17960:
	add	r10, r6, #15232
.L17885:
.LVL18285:
.LBE30324:
.LBE30350:
.LBB30351:
.LBB30336:
	mov	r3, #1
	vldr.32	s11, .L17972+12
	vldr.32	s15, .L17972+8
	strb	r3, [r5, #2932]
	vstr.32	s14, [r10, #4]
	vldr.32	s13, .L17972+20
	vdiv.f32	s12, s11, s14
	vdiv.f32	s11, s15, s14
	vldr.32	s15, [fp]
	vsub.f32	s15, s15, s13
	add	r3, r5, #2928
	vstr.32	s15, [r3, #12]
	vldr.32	s8, .L17972+24
	vldr.32	s13, [fp, #4]
	vsub.f32	s13, s13, s8
	vadd.f32	s9, s15, s12
	vstr.32	s13, [r10]
	vadd.f32	s8, s13, s11
	b	.L17887
.LVL18286:
.L17965:
	cmp	r8, #0
	beq	.L17878
	ldr	r2, [r5, #2936]
	sub	r2, r2, #1
	cmp	r2, #0
	str	r2, [r5, #2936]
.LVL18287:
	strble	r3, [r5, #2932]
	ble	.L17878
.L17879:
.LVL18288:
.LBE30336:
.LBE30351:
.LBB30352:
.LBB30345:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L17898
.LVL18289:
.LBE30345:
.LBE30352:
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	b	.L17903
.LVL18290:
.L17878:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
	cmp	r3, #1
	bls	.L17968
	ldr	r3, [r5, #2968]
	add	r3, r3, #1
	str	r3, [r5, #2968]
	b	.L17841
.LVL18291:
.L17909:
.LBB30353:
.LBB30337:
	vldr.32	s0, .L17972+4
	b	.L17897
.LVL18292:
.L17908:
	vldr.32	s17, .L17972+4
.LVL18293:
	b	.L17896
.LVL18294:
.L17968:
.LBE30337:
.LBE30353:
.LBB30354:
.LBI30354:
.LBB30355:
	add	r2, r6, #16384
	ldrb	r2, [r2, #3580]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17901
.LVL18295:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18296:
.LBE30355:
.LBE30354:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
.LVL18297:
.L17901:
	ldr	r2, [r5, #2964]
	add	r3, r3, #1
	add	r2, r2, #1
	strb	r3, [r5, #2956]
	str	r2, [r5, #2964]
	b	.L17841
.LVL18298:
.L17883:
.LBB30356:
.LBB30338:
	mov	r3, #45
	str	r3, [r5, #2936]
	b	.L17879
.L17973:
	.align	2
.L17972:
	.word	1065353216
	.word	0
	.word	1131413504
	.word	1134559232
	.word	1056964608
	.word	1113587712
	.word	1105199104
	.word	.LC10
	.word	logged_.28
	.word	.LC470
.LBE30338:
.LBE30356:
.LFE1053:
	.size	presentBottom, .-presentBottom
@@ dc ordinary
flushBatch:
.LVL10030:
.LFB442:
	@ args = 0, pretend = 0, frame = 368
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11}
	add	fp, r0, #12288
	ldr	r3, [fp, #3608]
	sub	sp, sp, #436
	str	r3, [sp, #104]
	ldrb	r3, [fp, #3832]	@ zero_extendqisi2
	mov	r10, r0
	cmp	r3, #0
	ldr	r5, [fp, #3604]
	ldr	r7, [fp, #3644]
	bne	.L10322
.LVL10031:
.L9960:
	ldr	r3, [sp, #104]
	subs	r3, r5, r3
.LVL10032:
	str	r3, [sp, #64]
	beq	.L9990
	cmp	r7, #0
	beq	.L9990
	add	r2, r10, #28672
	ldrb	r3, [r2, #936]	@ zero_extendqisi2
.LVL10033:
	str	r2, [sp, #100]
	cmp	r3, #0
	beq	.L9993
	add	r8, r10, #20480
	ldr	r2, [r2, #932]
	ldr	r3, [r8, #348]
	cmp	r2, r3
	beq	.L10323
.L9993:
	ldr	r3, .L10357+12
	ldr	r3, [r3]
	cmp	r3, #0
	beq	.L10029
	ldr	r4, .L10357+16
	ldr	r5, .L10357+20
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	add	r9, r10, #16384
	bls	.L10030
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10031
.L10029:
.LBB21150:
	ldr	r3, .L10357+44
	ldrb	r2, [r3, #-1105]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10324
.L10032:
.LBE21150:
.LBB21151:
.LBB21152:
	mov	r2, #0
	mov	r3, #1
.LBE21152:
.LBE21151:
	ldr	r1, [fp, #3604]
.LBB21155:
.LBB21153:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
.LBE21153:
.LBE21155:
	str	r1, [fp, #3608]
.LVL10034:
.LBB21156:
.LBI21151:
.LBB21154:
	ldr	r1, [fp, #3644]
	cmp	r0, r2
	str	r1, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
.LBE21154:
.LBE21156:
.LBB21157:
.LBB21158:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
.LVL10035:
.L9959:
.LBE21158:
.LBE21157:
	add	sp, sp, #436
	@ sp needed
	vldm	sp!, {d8-d11}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL10036:
.L10031:
.LBB21162:
.LBI21162:
.LBB21163:
.LBB21164:
.LBI21164:
.LBB21165:
	add	r3, r10, #20480
	ldr	r1, [r3, #356]
	ldr	r2, [r3, #348]
	cmp	r1, r2
.LVL10037:
	ldreq	r6, [r3, #352]
	movne	r6, #17
	addeq	r6, r6, #17
	bl	CtrGpu_queueCapacity
.LVL10038:
.LBE21165:
.LBE21164:
	cmp	r0, r6
	bcs	.L10325
.L10035:
.LBB21166:
	ldr	r3, .L10357+44
	ldrb	r2, [r3, #-1104]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10326
.L10039:
.LBE21166:
.LVL10039:
.LBB21167:
.LBI21167:
.LBB21168:
	mov	r0, r10
	add	r1, sp, #272
	bl	endFrameEarly
.LVL10040:
	mov	r0, r10
	add	r1, sp, #272
	bl	resumeFrame
.LVL10041:
.L10030:
.LBE21168:
.LBE21167:
.LBE21163:
.LBE21162:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	CtrDrawpath_batch
.LVL10042:
	cmp	r0, #0
	bne	.L10040
	ldr	r3, [sp, #100]
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10327
	add	r8, r10, #20480
	ldrb	r3, [r8, #2320]	@ zero_extendqisi2
	sub	r2, r3, #1
	cmp	r3, #4
	cmpne	r2, #1
	bls	.L10328
	mov	r0, r10
	bl	prophecyBatches
.LVL10043:
	cmp	r0, #0
	bne	.L10329
	ldrb	r3, [r8, #1639]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10330
	ldrb	r3, [r8, #2160]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10331
	ldrb	r4, [r8, #2280]	@ zero_extendqisi2
	cmp	r4, #0
	bne	.L10332
	ldrb	r5, [r8, #2401]	@ zero_extendqisi2
	cmp	r5, #0
	bne	.L10333
	ldr	r3, [fp, #3660]
	cmp	r3, #1
	bhi	.L10334
	ldr	r3, [sp, #100]
.LBB21178:
.LBB21179:
	ldr	r7, [fp, #3644]
.LBE21179:
.LBE21178:
	ldr	r3, [r3, #564]
	str	r3, [sp, #72]
	cmp	r3, #0
.LBB21453:
.LBB21454:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBE21454:
.LBE21453:
	beq	.L10100
.LVL10044:
.LBB21630:
.LBI21630:
.LBB21631:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB21632:
.LBB21633:
	ldr	r2, [r7, #12]
.LBE21633:
.LBE21632:
	lsrne	r3, r3, #5
.LVL10045:
.LBB21636:
.LBI21632:
.LBB21634:
	rsb	r3, r3, #0
.LVL10046:
	and	r3, r3, #6
.LVL10047:
	bic	r2, r2, #6
	orr	r2, r2, r3
.LBE21634:
.LBE21636:
.LBB21637:
.LBB21638:
	ldr	r1, [sp, #72]
.LBE21638:
.LBE21637:
.LBB21640:
.LBB21635:
	str	r2, [r7, #12]
.LVL10048:
.LBE21635:
.LBE21640:
.LBB21641:
.LBI21637:
.LBB21639:
	ldr	r2, [r1, #12]
	add	r4, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	add	r6, r10, #16000
	str	r5, [sp, #80]
	add	r5, r10, #16064
	str	r4, [sp, #68]
	str	r4, [sp, #76]
	str	r3, [r1, #12]
.LVL10049:
.LBE21639:
.LBE21641:
.LBB21642:
	add	r6, r6, #60
	add	r5, r5, #12
.LVL10050:
.L10103:
	mov	ip, r4
	ldr	lr, [r6, #4]!
	add	r4, r4, #20
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
	cmp	r6, r5
	str	r3, [ip]
	bne	.L10103
.LBE21642:
.LBB21643:
.LBB21644:
	mov	r3, #0
	str	r3, [sp, #288]
	mov	r3, #512
.LBE21644:
.LBE21643:
	add	r4, r10, #24576
.LBB21648:
.LBB21645:
	str	r3, [sp, #276]
.LBE21645:
.LBE21648:
	ldrb	r3, [r4, #1464]	@ zero_extendqisi2
.LBB21649:
.LBB21650:
	mov	r2, #4
.LBE21650:
.LBE21649:
	cmp	r3, #2
.LBB21653:
.LBB21654:
	ldr	r3, .L10357+24
	add	r1, sp, #272
	strh	r3, [r1]	@ movhi
.LBE21654:
.LBE21653:
.LBB21656:
.LBB21657:
	movne	r3, #3
.LBE21657:
.LBE21656:
.LBB21658:
.LBB21659:
	addeq	r1, sp, #280
	addeq	r1, r1, #2
.LBE21659:
.LBE21658:
.LBB21662:
.LBB21651:
	str	r2, [sp, #280]
.LBE21651:
.LBE21662:
.LBB21663:
.LBB21660:
	strheq	r2, [r1]	@ movhi
	add	r2, sp, #272
	strh	r3, [r2, #2]	@ movhi
.LBE21660:
.LBE21663:
.LBB21664:
.LBB21665:
	ldrb	r3, [r4, #1477]	@ zero_extendqisi2
	add	r2, r2, #2
	cmp	r3, #0
.LBE21665:
.LBE21664:
.LBB21690:
.LBB21646:
	ldr	r5, [sp, #80]
.LBE21646:
.LBE21690:
.LVL10051:
.LBB21691:
.LBI21643:
.LBB21647:
.LBE21647:
.LBE21691:
.LBB21692:
.LBI21653:
.LBB21655:
.LBE21655:
.LBE21692:
.LBB21693:
.LBI21649:
.LBB21652:
.LBE21652:
.LBE21693:
.LBB21694:
.LBI21694:
.LBB21695:
.LBE21695:
.LBE21694:
.LBB21696:
.LBI21658:
.LBB21661:
.LBE21661:
.LBE21696:
.LBB21697:
.LBI21664:
.LBB21688:
	beq	.L10105
	mov	r0, r10
	bl	palWeightNow
.LVL10052:
	mov	r3, #0
	ldr	r1, [r4, #1468]
	add	r2, r4, #1472
	cmp	r1, #255
	vstr.32	s0, [r2, #8]
	vmov.f32	s15, s0
	strb	r3, [r4, #1477]
	bhi	.L10105
.LBB21666:
.LVL10053:
.LBB21667:
.LBI21667:
.LBB21668:
	vcmp.f32	s0, #0
.LBE21668:
.LBE21667:
	mov	r3, #12
.LBB21682:
.LBB21677:
	vmrs	APSR_nzcv, FPSCR
.LBE21677:
.LBE21682:
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldrb	r3, [r3, #204]	@ zero_extendqisi2
.LBB21683:
.LBB21678:
	bls	.L10307
.LVL10054:
.LBB21669:
.LBI21669:
.LBB21670:
	vldr.32	s14, .L10357
	vcmp.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10308
	vldr.32	s13, .L10357+4
	vldr.32	s14, .L10357+8
	vmla.f32	s14, s0, s13
	vcvt.u32.f32	s14, s14
	vstr.32	s14, [sp, #80]	@ int
	ldrb	r5, [sp, #80]	@ zero_extendqisi2
.LVL10055:
.LBE21670:
.LBE21669:
.LBE21678:
.LBE21683:
	cmp	r5, r3
	beq	.L10110
.LVL10056:
.L10138:
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldr	r0, [r3, #208]
	ldr	r2, [r8, #348]
	add	r0, r0, #30
	cmp	r0, r2
	addhi	r0, r2, #60
	strhi	r0, [r3, #212]
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	str	r2, [r3, #208]
	strb	r5, [r3, #204]
.L10105:
.LBE21666:
	add	r4, r4, #1472
	vldr.32	s15, [r4, #8]
.LVL10057:
.LBE21688:
.LBE21697:
.LBB21698:
.LBI21698:
.LBB21699:
	vcmp.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	bls	.L10112
.LVL10058:
.LBB21700:
.LBI21700:
.LBB21701:
	vldr.32	s14, .L10357
	vcmp.f32	s15, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10114
.LVL10059:
.L10110:
	vldr.32	s13, .L10357+4
	vldr.32	s14, .L10357+8
	vmla.f32	s14, s15, s13
.LBE21701:
.LBE21700:
.LBE21699:
.LBE21698:
	vcvt.u32.f32	s15, s14
.LVL10060:
	vmov	r3, s15	@ int
	lsl	r3, r3, #24
.LVL10061:
.L10139:
.LBB21702:
.LBI21702:
.LBB21703:
.LBE21703:
.LBE21702:
	ldr	r8, [sp, #68]
	add	r6, sp, #292
.LBB21705:
.LBB21704:
	str	r3, [sp, #284]
.LVL10062:
.LBE21704:
.LBE21705:
	ldmia	r8!, {r0, r1, r2, r3}
	stmia	r6!, {r0, r1, r2, r3}
	ldr	r3, [r8]
	add	r4, sp, #312
	str	r3, [r6]
.LVL10063:
.LBB21706:
.LBI21706:
.LBB21707:
	ldr	r3, .L10357+108
.LBE21707:
.LBE21706:
	add	r5, sp, #172
.LBB21709:
.LBB21708:
	str	r3, [sp, #292]
.LVL10064:
.LBE21708:
.LBE21709:
	ldmia	r5!, {r0, r1, r2, r3}
	stmia	r4!, {r0, r1, r2, r3}
	ldr	r3, [r5]
	add	ip, sp, #332
	add	lr, sp, #192
	str	r3, [r4]
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
.LBB21710:
.LBB21711:
.LBB21712:
.LBB21713:
	mov	r4, #1
.LBE21713:
.LBE21712:
.LBE21711:
.LBE21710:
	str	r3, [ip]
	ldr	r5, [sp, #100]
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL10065:
	mov	r3, r5
	ldr	lr, [r3, #580]	@ float
.LVL10066:
	add	r3, r3, #540
	ldrsb	r3, [r3]
.LVL10067:
.LBB21721:
.LBB21718:
	ldr	r2, .L10357+128
.LBB21716:
.LBB21714:
	ldr	ip, .L10357+124
.LBE21714:
.LBE21716:
.LBE21718:
.LBE21721:
	mov	r1, r7
	ldr	r6, [r5, #572]	@ float
	ldr	r7, [r5, #568]	@ float
.LVL10068:
	ldr	r5, [r5, #576]	@ float
.LVL10069:
.LBB21722:
.LBI21710:
.LBB21719:
.LBB21717:
.LBI21712:
.LBB21715:
	strb	r4, [ip, r3]
.LVL10070:
.LBE21715:
.LBE21717:
.LBE21719:
.LBE21722:
	mov	r0, #0
.LBB21723:
.LBB21720:
	add	r3, r2, r3, lsl #4
.LVL10071:
	str	r5, [r3, #4]	@ float
	str	r7, [r3, #12]	@ float
	str	r6, [r3, #8]	@ float
	str	lr, [r3]	@ float
.LVL10072:
.LBE21720:
.LBE21723:
	bl	C3D_TexBind
.LVL10073:
	mov	r0, r4
	ldr	r1, [sp, #72]
	bl	C3D_TexBind
.LVL10074:
.LBB21724:
	mov	r4, #0
	add	r5, sp, #272
.LVL10075:
.L10116:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10076:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10077:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL10078:
	bne	.L10116
.LBE21724:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10117
.LVL10079:
.LBB21725:
.LBI21725:
.LBB21726:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10117
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10335
.LVL10080:
.L10117:
.LBE21726:
.LBE21725:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10081:
.L10118:
.LBB21727:
	mov	r4, #0
.LVL10082:
	ldr	r5, [sp, #76]
.LVL10083:
.L10119:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10084:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10085:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL10086:
	bne	.L10119
.LVL10087:
.L10320:
.LBE21727:
	mov	r4, #0
	ldr	r3, .L10357+60
	ldr	r0, [fp, #3768]
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
	bl	C3D_BindProgram
.LVL10088:
	strb	r4, [r9, #3209]
.L10040:
.LBE21631:
.LBE21630:
	mov	r2, #1
	ldr	r3, [r9, #3512]
	strb	r2, [r9, #3540]
	cmp	r3, #0
	ldrge	r1, [r9, #3420]
	addge	r3, r3, r3, lsl #5
	addge	r3, r1, r3, lsl #3
	strb	r2, [r9, #3552]
	strbge	r2, [r3, #41]
.LBB21730:
.LBB21731:
	mov	r2, #1
	mov	r1, #0
.LBE21731:
.LBE21730:
	ldr	r3, [fp, #3604]
	ldr	r0, [sp, #100]
	str	r3, [fp, #3608]
	ldr	r3, [r0, #784]
	add	r3, r3, r2
	str	r3, [r0, #784]
.LVL10089:
.LBB21733:
.LBI21730:
.LBB21732:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
	ldr	r3, [fp, #3644]
	cmp	r0, r1
	str	r3, [fp, #3648]
	str	r2, [fp, #3660]
	strb	r2, [fp, #3664]
	strb	r1, [fp, #3772]
.LBE21732:
.LBE21733:
.LBB21734:
.LBB21159:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L9959
.LVL10090:
.L9990:
.LBE21159:
.LBE21734:
.LBB21735:
.LBB21160:
	mov	r2, #0
	mov	r3, #1
.LVL10091:
	ldrb	r1, [fp, #3630]	@ zero_extendqisi2
.LBE21160:
.LBE21735:
	str	r5, [fp, #3608]
.LVL10092:
.LBB21736:
.LBI21157:
.LBB21161:
	cmp	r1, r2
	str	r7, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L9959
.LVL10093:
.L10322:
.LBE21161:
.LBE21736:
.LBB21737:
.LBI21737:
.LBB21738:
	mov	ip, #0
	add	r2, fp, #3616
	strb	ip, [fp, #3832]
.LVL10094:
	ldrh	r2, [r2, #13]	@ unaligned
	add	r1, r0, #15936
	str	r2, [sp, #128]
	mov	r2, r1
	add	lr, r0, #28672
	ldr	r0, [fp, #3660]
.LVL10095:
	ldr	r2, [r2, #8]	@ unaligned
	str	r0, [sp, #108]
.LVL10096:
	ldrb	r0, [fp, #3664]	@ zero_extendqisi2
	str	r1, [sp, #116]
	str	r0, [sp, #120]
	ldrb	r0, [fp, #3772]	@ zero_extendqisi2
	add	r3, sp, #272
	str	r0, [sp, #124]
	ldr	r0, [r1]	@ unaligned
	ldr	r1, [r1, #4]	@ unaligned
	ldr	r4, [fp, #3836]
	ldr	r6, [fp, #3840]
	str	r3, [sp, #132]
	stmia	r3!, {r0, r1, r2}
.LVL10097:
	ldr	r3, [lr, #564]
	cmp	r4, #1
	str	lr, [sp, #100]
	str	r6, [sp, #96]
	str	r3, [sp, #112]
.LVL10098:
	bls	.L9961
.LBB21739:
.LVL10099:
	cmp	r6, ip
	beq	.L9963
	add	r8, r10, #16192
	add	r8, r8, #8
.LVL10100:
	str	r7, [sp, #80]
.LBB21740:
.LBB21741:
	mov	r6, ip
	mov	r7, r8
	mov	r9, r5
	add	r3, r10, #19200
.LVL10101:
	str	r3, [sp, #88]
	ldrb	r2, [r8, #16]	@ zero_extendqisi2
.LBB21742:
.LBB21743:
	add	r3, r10, #16384
.LBE21743:
.LBE21742:
.LBE21741:
.LBE21740:
	str	ip, [sp, #84]
.LBB21766:
.LBB21763:
.LBB21758:
.LBB21753:
	str	r3, [sp, #92]
	str	r4, [sp, #76]
.LVL10102:
.L9964:
.LBE21753:
.LBE21758:
	cmp	r2, r6
	bls	.L10336
.L9981:
	ldr	r0, [r8, #4]!
.LVL10103:
.LBB21759:
.LBI21742:
.LBB21754:
	ldrb	r1, [r0, #4]	@ zero_extendqisi2
	and	r1, r1, #15
.LVL10104:
	add	r3, r1, #15
	and	r3, r3, #15
	cmp	r3, #2
	bls	.L10318
	cmp	r1, #12
	beq	.L10318
	ands	r3, r1, #11
	bne	.L10314
	ldr	r5, [r0]
	cmp	r5, #0
	beq	.L10314
.LBE21754:
.LBE21759:
	ldr	ip, [fp, #3852]
.LBB21760:
.LBB21755:
	ldr	lr, [ip, #20]
	ldr	r2, [ip, #24]
	mul	lr, r2, lr
.LVL10105:
.LBB21744:
	cmp	lr, #0
	ble	.L10314
	ldr	r2, [ip, #28]
	b	.L9970
.L10358:
	.align	2
.L10357:
	.word	1065353216
	.word	1132396544
	.word	1056964608
	.word	gpuCmdBuf
	.word	gpuCmdBufOffset
	.word	gpuCmdBufSize
	.word	3651
	.word	-1030792151
	.word	.LC304
	.word	.LC312
	.word	.LC308
	.word	.LANCHOR13
	.word	.LC303
	.word	921140
	.word	3892
	.word	__C3D_Context
	.word	921155
	.word	983295
	.word	-8355712
	.word	.LC299
	.word	.LC306
	.word	.LC311
	.word	.LC297
	.word	.LC298
	.word	.LC305
	.word	.LC310
	.word	.LC313
	.word	983055
	.word	196611
	.word	6227188
	.word	65540
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	-831624408
	.word	1315859240
	.word	.LC77
	.word	.LC300
	.word	.LC301
	.word	.LC302
	.word	.LC307
	.word	65537
	.word	5505108
	.word	15663343
.LVL10106:
.L10337:
	add	r3, r3, #1
.LVL10107:
	cmp	lr, r3
	add	r2, r2, #60
	beq	.L10314
.LVL10108:
.L9970:
	cmp	r0, r2
	bne	.L10337
.LBE21744:
.LVL10109:
	ldr	r2, [r10, #736]
.LBB21745:
	mov	r4, #0
.LBE21745:
	sub	r2, ip, r2
	ldr	ip, .L10357+28
	asr	r2, r2, #2
	mul	r2, ip, r2
.LVL10110:
.LBB21748:
	ldrh	ip, [r0, #8]
	ldrh	lr, [r0, #10]
.LVL10111:
	str	ip, [sp, #64]
	ldr	ip, [sp, #88]
	str	r0, [sp, #68]
	add	ip, ip, #68
	str	r5, [sp, #72]
	b	.L9973
.LVL10112:
.L9971:
	add	r4, r4, #1
.LVL10113:
	cmp	r4, #16
	add	ip, ip, #20
	beq	.L10338
.LVL10114:
.L9973:
.LBB21746:
.LBE21746:
.LBB21747:
	ldr	r0, [ip]
	cmp	r2, r0
	bne	.L9971
	ldr	r0, [ip, #4]
	cmp	r0, r3
	bne	.L9971
	ldr	r0, [ip, #8]
	cmp	r0, r1
	bne	.L9971
	ldrh	r0, [ip, #12]
	cmp	r0, lr
	bne	.L9971
	ldrh	r0, [ip, #14]
	ldr	r5, [sp, #64]
	cmp	r0, r5
	bne	.L9971
.LVL10115:
	add	r3, r4, r4, lsl #2
.LVL10116:
	add	r3, r10, r3, lsl #2
	add	r3, r3, #19200
	ldrb	ip, [r3, #84]	@ zero_extendqisi2
	b	.L9972
.LVL10117:
.L10314:
.LBE21747:
.LBE21748:
.LBE21755:
.LBE21760:
.LBE21763:
.LBE21766:
.LBE21739:
.LBB21769:
	ldr	r3, .L10357+44
	mov	r5, r9
	ldrb	r2, [r3, #-1106]	@ zero_extendqisi2
	ldr	r4, [sp, #76]
	cmp	r2, #0
	ldr	r7, [sp, #80]
.LBE21769:
.LBB21770:
	bne	.L9963
	mov	r2, #1
	mov	r1, r4
	ldr	r0, .L10357+32
	strb	r2, [r3, #-1106]
	bl	logWarn
.LVL10118:
.LBE21770:
	ldr	r3, [fp, #3840]
.LBB21771:
	ldr	r4, [fp, #3836]
.LBE21771:
	str	r3, [sp, #96]
.L9961:
.LBB21772:
.LVL10119:
	cmp	r4, #0
	beq	.L9988
.LVL10120:
.L9963:
	mov	r4, #0
	ldr	r2, [sp, #96]
.L9989:
.LVL10121:
	mov	r1, #0
	mov	r0, r10
	bl	addHoldDraw
.LVL10122:
	ldr	r3, [fp, #3836]
	add	r4, r4, #1
.LVL10123:
	cmp	r4, r3
.LBE21772:
	ldr	r2, [fp, #3840]
.LBB21773:
	bcc	.L9989
	str	r2, [sp, #96]
.LVL10124:
.L9988:
.LBE21773:
	mov	r0, r10
	ldr	r1, [sp, #96]
	ldr	r2, [fp, #3844]
	bl	addHoldDraw
.LVL10125:
	mov	r2, #0
	str	r2, [fp, #3836]
	str	r2, [fp, #3840]
	str	r2, [fp, #3844]
	ldr	r2, [sp, #104]
	ldr	r1, [sp, #112]
	str	r2, [fp, #3608]
	ldr	r2, [sp, #100]
	ldr	r3, [sp, #132]
	str	r5, [fp, #3604]
	str	r7, [fp, #3644]
	str	r1, [r2, #564]
	ldmia	r3!, {r0, r1, r2}
	ldr	r3, [sp, #116]
	add	ip, fp, #3616
	str	r0, [r3]	@ unaligned
	str	r1, [r3, #4]	@ unaligned
	str	r2, [r3, #8]	@ unaligned
	ldr	r3, [sp, #108]
	str	r3, [fp, #3660]
	ldr	r3, [sp, #120]
	strb	r3, [fp, #3664]
	ldr	r3, [sp, #124]
	strb	r3, [fp, #3772]
	ldr	r3, [sp, #128]
	strh	r3, [ip, #13]	@ unaligned
.LVL10126:
	b	.L9960
.LVL10127:
.L10324:
.LBE21738:
.LBE21737:
.LBB21792:
	mov	r2, #1
	ldr	r0, .L10357+36
	strb	r2, [r3, #-1105]
	bl	logWarn
.LVL10128:
	b	.L10032
.L10323:
.LBE21792:
.LBB21793:
.LBB21794:
	vldr.32	s13, .L10357+132
	vldr.32	s12, .L10357+136
	vmov.f32	s11, s13
	vmov.f32	s10, s12
	ldr	r3, [sp, #104]
	ldr	r2, [fp, #3600]
	add	r3, r3, r3, lsl #1
	add	r1, r5, r5, lsl #1
	add	r3, r2, r3, lsl #3
	add	r2, r2, r1, lsl #3
.L9994:
.LVL10129:
.LBB21795:
.LBB21796:
	vldr.32	s14, [r3]
.LVL10130:
	vcmpe.f32	s14, s10
	vldr.32	s15, [r3, #4]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s14
	vmovle.f32	s10, s14
.LVL10131:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s12
	vmovle.f32	s11, s14
.LVL10132:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s15
	vmovle.f32	s12, s15
.LVL10133:
	vmrs	APSR_nzcv, FPSCR
.LBE21796:
	add	r3, r3, #24
.LVL10134:
	vmovle.f32	s13, s15
.LVL10135:
	cmp	r2, r3
	bne	.L9994
.LVL10136:
.LBE21795:
.LBB21797:
	ldr	r3, [fp, #3660]
.LVL10137:
	cmp	r3, #0
	beq	.L9995
.LVL10138:
	ldr	r2, [fp, #3648]
	cmp	r3, #1
	str	r2, [sp, #136]
.LVL10139:
	beq	.L10144
.LVL10140:
	ldr	r2, [fp, #3652]
	cmp	r3, #2
	str	r2, [sp, #140]
.LVL10141:
	beq	.L10145
.LVL10142:
	ldr	r3, [fp, #3656]
	mov	r1, #2
	str	r3, [sp, #144]
.LVL10143:
	mov	r3, #3
.LVL10144:
.L9996:
.LBE21797:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	streq	r3, [sp, #76]
	beq	.L9999
	add	r1, r1, #2
	str	r1, [sp, #76]
.L9997:
.LVL10145:
	add	r3, sp, r3, lsl #2
.LVL10146:
	str	r2, [r3, #136]
.LBB21798:
.LVL10147:
.L9999:
.LBB21799:
	vcvt.f64.f32	d7, s10
	vmov.f64	d10, d7
	vcvt.f64.f32	d7, s11
	vmov.f64	d9, d7
	vcvt.f64.f32	d7, s12
	vmov.f64	d11, d7
	vcvt.f64.f32	d7, s13
.LBE21799:
	mov	r7, #0
.LBB21845:
	vmov.f64	d8, d7
.LBB21800:
.LBB21801:
	add	r3, r10, #15808
	add	r3, r3, #56
	str	r3, [sp, #80]
	add	r3, sp, #136
	str	r3, [sp, #72]
	add	r3, sp, #152
	add	r6, sp, #272
	add	r9, r10, #16384
	str	r3, [sp, #68]
	str	fp, [sp, #88]
.LVL10148:
.L10028:
.LBE21801:
.LBE21800:
	ldr	r3, [sp, #72]
	ldr	r4, [r3], #4
	str	r3, [sp, #72]
.LVL10149:
.LBB21838:
.LBI21800:
.LBB21831:
	ldr	r3, [sp, #80]
	cmp	r4, r3
	beq	.L10000
.LVL10150:
.LBB21802:
	ldr	ip, [r10, #740]
	cmp	ip, #0
	movne	r2, #0
	ldrne	r3, [r10, #736]
	beq	.L10002
.LVL10151:
.L10012:
.LBB21803:
	ldrb	r1, [r3]	@ zero_extendqisi2
	cmp	r1, #0
	beq	.L10004
	ldr	r5, [r3, #28]
	cmp	r5, #0
	beq	.L10004
.LVL10152:
.LBB21804:
	ldr	lr, [r3, #20]
	ldr	r1, [r3, #24]
	mul	lr, r1, lr
	cmp	lr, #0
	movgt	r0, #0
	ble	.L10004
.LVL10153:
.L10008:
.LBB21805:
.LBE21805:
.LBB21806:
	cmp	r4, r5
	ldr	r1, [r5, #52]
	beq	.L10006
	cmp	r4, r1
	beq	.L10148
.LBE21806:
	add	r0, r0, #1
.LVL10154:
	cmp	r0, lr
	add	r5, r5, #60
.LVL10155:
	bne	.L10008
.LVL10156:
.L10004:
.LBE21804:
.LBE21803:
	add	r2, r2, #1
.LVL10157:
	cmp	r2, ip
	add	r3, r3, #100
.LVL10158:
	bne	.L10012
.LVL10159:
.L10002:
.LBE21802:
.LBB21813:
	ldr	r3, [sp, #100]
	ldr	r3, [r3, #464]
	cmp	r3, #0
	beq	.L10013
	mov	r2, #0
	ldr	r1, [r3, #-16]
	sub	r3, r3, #4
.LBB21814:
.LBB21815:
.LVL10160:
.LBE21815:
.LBE21814:
	cmp	r1, r2
	ble	.L10013
.L10020:
.LBB21821:
	ldr	r5, [r3, #4]!
.LVL10161:
.LBB21816:
	add	ip, r5, #28
	cmp	r4, ip
	add	r0, r5, #52
	beq	.L10151
.LVL10162:
.LBE21816:
.LBE21821:
.LBB21822:
.LBB21817:
	cmp	r4, r0
	beq	.L10339
.LBE21817:
.LBE21822:
	add	r2, r2, #1
.LVL10163:
.LBB21823:
.LBB21818:
.LBE21818:
.LBE21823:
	cmp	r1, r2
	bgt	.L10020
.LVL10164:
.L10013:
.LBE21813:
.LBB21826:
	ldr	r1, [r9, #3424]
	cmp	r1, #0
	beq	.L10024
	ldr	r2, [r9, #3420]
	mov	r3, #0
	add	r2, r2, #12
	b	.L10023
.LVL10165:
.L10021:
	add	r3, r3, #1
.LVL10166:
	cmp	r3, r1
	add	r2, r2, #264
	beq	.L10024
.LVL10167:
.L10023:
	cmp	r4, r2
	bne	.L10021
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L10357+40
	bl	snprintf
.LVL10168:
.L10022:
.LBE21826:
.LBE21831:
.LBE21838:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10169:
	mov	r2, #40
	mov	r5, r0
.LVL10170:
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10171:
	bl	memset
.LVL10172:
	b	.L10003
.LVL10173:
.L10318:
.LBE21845:
.LBE21798:
.LBE21794:
.LBE21793:
.LBB21861:
.LBB21791:
.LBB21774:
.LBB21767:
.LBB21764:
	add	r6, r6, #1
.LVL10174:
	cmp	r2, r6
	bhi	.L9981
.L10336:
.LBE21764:
.LBE21767:
	ldr	r3, [sp, #84]
	ldr	r2, [sp, #96]
	add	r3, r3, #1
	cmp	r3, r2
	str	r3, [sp, #84]
.LVL10175:
	beq	.L9982
	add	r7, r7, #24
	mov	r8, r7
.LBB21768:
.LBB21765:
	mov	r6, #0
.LVL10176:
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	b	.L9964
.LVL10177:
.L10338:
.LBB21761:
.LBB21756:
	ldr	ip, [sp, #64]
	cmp	r1, #0
	mul	lr, ip, lr
	ldr	r0, [sp, #68]
	ldr	r5, [sp, #72]
.LVL10178:
	beq	.L9974
.LVL10179:
.LBB21749:
.LBB21750:
	cmp	lr, #0
	movne	r4, #0
.LVL10180:
	subne	r5, r5, #2
	strne	r8, [sp, #64]
	beq	.L9976
.LVL10181:
.L9980:
	ldrh	ip, [r5, #2]!
	add	r4, r4, #1
.LVL10182:
	add	ip, ip, #1
	tst	ip, #14
	moveq	ip, #1
	movne	ip, #0
.LVL10183:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L9980
.LVL10184:
.L10317:
	ldr	r8, [sp, #64]
.LVL10185:
.L9978:
.LBE21750:
.LBE21749:
	ldr	r5, [sp, #92]
	ldr	lr, [r5, #3204]
.LVL10186:
	add	r4, lr, #1
	and	lr, lr, #15
.LVL10187:
	add	lr, lr, lr, lsl #2
.LVL10188:
	add	lr, r10, lr, lsl #2
	str	r4, [r5, #3204]
.LVL10189:
	add	lr, lr, #19200
	ldrh	r4, [r0, #10]
.LVL10190:
	ldrh	r0, [r0, #8]
	strd	r2, [lr, #68]
.LVL10191:
	str	r1, [lr, #76]
	strh	r4, [lr, #80]	@ movhi
	strh	r0, [lr, #82]	@ movhi
	strb	ip, [lr, #84]
.LVL10192:
.L9972:
.LBE21756:
.LBE21761:
	cmp	ip, #0
	beq	.L10314
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	add	r6, r6, #1
.LVL10193:
	b	.L9964
.LVL10194:
.L9974:
.LBB21762:
.LBB21757:
.LBB21751:
.LBB21752:
	cmp	lr, #0
	movne	r4, r1
.LVL10195:
	subne	r5, r5, #4
	strne	r8, [sp, #64]
	beq	.L9976
.LVL10196:
.L9979:
	ldr	ip, [r5, #4]!
	add	r4, r4, #1
.LVL10197:
	add	ip, ip, #1
	tst	ip, #254
	moveq	ip, #1
	movne	ip, #0
.LVL10198:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L9979
	b	.L10317
.LVL10199:
.L9976:
.LBE21752:
.LBE21751:
	mov	ip, #1
	b	.L9978
.LVL10200:
.L9982:
.LBE21757:
.LBE21762:
.LBE21765:
.LBE21768:
.LBE21774:
.LBB21775:
	ldr	r2, .L10357+44
	mov	r5, r9
	ldrb	r3, [r2, #-1107]	@ zero_extendqisi2
.LVL10201:
	ldr	r4, [sp, #76]
	cmp	r3, #0
	ldr	r7, [sp, #80]
.LBE21775:
.LVL10202:
.LBB21776:
	bne	.L9987
	b	.L10340
.LVL10203:
.L10341:
.LBE21776:
.LBB21777:
.LBB21778:
	bl	C3D_GetTexEnv
.LVL10204:
	mov	r3, #4
	mov	r2, #2
	mov	r6, r3
.LVL10205:
.L9985:
.LBB21779:
.LBI21779:
.LBB21780:
	strh	r2, [r0, #16]	@ movhi
.LVL10206:
.LBE21780:
.LBE21779:
	mov	r1, #0
	mov	r0, r10
	ldr	r2, [fp, #3840]
	strb	r3, [fp, #3833]
	bl	addHoldDraw
.LVL10207:
.LBE21778:
	subs	r4, r4, r6
.LVL10208:
	beq	.L9983
.LVL10209:
.L9987:
.LBB21785:
	cmp	r4, #3
	mov	r0, #0
	bhi	.L10341
.LVL10210:
	cmp	r4, #1
	beq	.L10342
	bl	C3D_GetTexEnv
.LVL10211:
	mov	r3, #2
	mov	r2, #1
	mov	r6, r3
	b	.L9985
.L10342:
.LVL10212:
	bl	C3D_GetTexEnv
.LVL10213:
.LBB21783:
.LBB21781:
	mov	r1, #0
.LBE21781:
.LBE21783:
	ldr	r2, [fp, #3840]
.LBB21784:
.LBB21782:
	strh	r1, [r0, #16]	@ movhi
.LVL10214:
.LBE21782:
.LBE21784:
	mov	r0, r10
	strb	r4, [fp, #3833]
	bl	addHoldDraw
.LVL10215:
.LBE21785:
.L9983:
.LBE21777:
	mov	r0, #0
	bl	C3D_GetTexEnv
.LVL10216:
.LBB21786:
.LBI21786:
.LBB21787:
	mov	r3, #0
	strh	r3, [r0, #16]	@ movhi
.LVL10217:
.LBE21787:
.LBE21786:
	mov	r3, #1
	strb	r3, [fp, #3833]
	ldr	r3, [fp, #3840]
	str	r3, [sp, #96]
	b	.L9988
.LVL10218:
.L10340:
.LBB21788:
	mov	r3, #1
	mov	r1, r4
	ldr	r0, .L10357+48
	strb	r3, [r2, #-1107]
	bl	logWarn
.LVL10219:
.LBE21788:
.LBB21789:
	ldr	r4, [fp, #3836]
.LBE21789:
.LBB21790:
.LVL10220:
	cmp	r4, #0
	bne	.L9987
	b	.L9983
.LVL10221:
.L10327:
.LBE21790:
.LBE21791:
.LBE21861:
.LBB21862:
.LBI21178:
.LBB21450:
	add	r8, sp, #272
.LBB21180:
	mov	r4, r0
.LBE21180:
	mov	r5, r8
.LBB21193:
.LBB21181:
.LBB21182:
	mov	r6, r0
.LBE21182:
.LBE21181:
.LBE21193:
	ldr	r2, [fp, #3644]
	add	r7, sp, #152
.LBB21194:
.LBB21195:
	ldr	r3, [r2, #12]
.LBE21195:
.LBE21194:
	str	r2, [sp, #72]
.LVL10222:
.LBB21197:
.LBI21194:
.LBB21196:
	bic	r3, r3, #6
	str	r3, [r2, #12]
.LVL10223:
.LBE21196:
.LBE21197:
	ldr	r3, [sp, #100]
.LBB21198:
.LBB21188:
.LBB21183:
	str	r7, [sp, #76]
.LBE21183:
.LBE21188:
.LBE21198:
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	str	r3, [sp, #68]
.LVL10224:
.LBB21199:
.L10042:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10225:
	mov	lr, r7
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r5, r5, #20
	str	r3, [lr]
.LBB21189:
.LBI21181:
.LBB21184:
	ldr	r3, .L10357+108
.LBE21184:
.LBE21189:
	add	r4, r4, #1
.LVL10226:
.LBB21190:
.LBB21185:
	str	r3, [r5, #-20]
	mvn	r3, #0
.LBE21185:
.LBE21190:
	cmp	r4, #6
.LBB21191:
.LBB21186:
	stmdb	r5, {r3, r6}
.LBE21186:
.LBE21191:
	add	r7, r7, #20
.LBB21192:
.LBB21187:
	str	r6, [r5, #-16]
	str	r6, [r5, #-12]
.LBE21187:
.LBE21192:
.LVL10227:
	bne	.L10042
.LBE21199:
	ldr	r3, [sp, #68]
	ldr	r7, [sp, #76]
	cmp	r3, #2
	beq	.L10343
.LVL10228:
.LBB21200:
.LBI21200:
.LBB21201:
.LBI21201:
.LBB21202:
.LBE21202:
.LBE21201:
.LBB21206:
.LBI21206:
.LBB21207:
.LBE21207:
.LBE21206:
.LBB21209:
.LBI21209:
.LBB21210:
.LBE21210:
.LBE21209:
.LBB21213:
.LBI21213:
.LBB21214:
.LBE21214:
.LBE21213:
.LBE21200:
.LBB21225:
.LBI21225:
.LBB21226:
.LBI21226:
.LBB21227:
.LBE21227:
.LBE21226:
.LBB21231:
.LBI21231:
.LBB21232:
.LBE21232:
.LBE21231:
.LBB21234:
.LBI21234:
.LBB21235:
.LBE21235:
.LBE21234:
.LBB21237:
.LBI21237:
.LBB21238:
.LBE21238:
.LBE21237:
.LBE21225:
.LBB21248:
.LBI21248:
.LBB21249:
.LBI21249:
.LBB21250:
.LBE21250:
.LBE21249:
.LBB21253:
.LBI21253:
.LBB21254:
.LBE21254:
.LBE21253:
.LBB21256:
.LBI21256:
.LBB21257:
.LBE21257:
.LBE21256:
.LBB21259:
.LBI21259:
.LBB21260:
.LBE21260:
.LBE21259:
.LBE21248:
.LBB21267:
.LBI21267:
.LBB21268:
.LBI21268:
.LBB21269:
.LBE21269:
.LBE21268:
.LBB21272:
.LBI21272:
.LBB21273:
.LBE21273:
.LBE21272:
.LBB21275:
.LBI21275:
.LBB21276:
.LBE21276:
.LBE21275:
.LBB21278:
.LBI21278:
.LBB21279:
.LBE21279:
.LBE21278:
.LBE21267:
.LBB21286:
.LBI21286:
.LBB21287:
.LBE21287:
.LBE21286:
.LBB21291:
.LBB21241:
.LBB21228:
	mvn	r3, #0
.LBE21228:
.LBE21241:
.LBE21291:
.LBB21292:
.LBB21217:
.LBB21203:
	mov	r1, #16
.LBE21203:
.LBE21217:
.LBE21292:
.LBB21293:
.LBB21288:
	mov	r0, #223
.LBE21288:
.LBE21293:
.LBB21294:
.LBB21242:
.LBB21229:
	str	r3, [sp, #304]
.LBE21229:
.LBE21242:
.LBE21294:
.LBB21295:
.LBB21281:
.LBB21270:
	str	r3, [sp, #344]
.LBE21270:
.LBE21281:
.LBE21295:
.LBB21296:
.LBB21218:
.LBB21211:
	mov	r2, #4
.LBE21211:
.LBE21218:
.LBE21296:
.LBB21297:
.LBB21243:
.LBB21239:
	mov	r3, #2
.LBE21239:
.LBE21243:
.LBE21297:
.LBB21298:
.LBB21289:
	add	ip, sp, #352
.LVL10229:
.LBE21289:
.LBE21298:
.LBB21299:
.LBB21219:
.LBB21204:
	str	r6, [sp, #288]
.LBE21204:
.LBE21219:
.LBE21299:
.LBB21300:
.LBB21244:
.LBB21230:
	str	r6, [sp, #296]
.LBE21230:
.LBE21244:
.LBB21245:
.LBB21236:
	str	r4, [sp, #300]
.LBE21236:
.LBE21245:
.LBE21300:
.LBB21301:
.LBB21282:
.LBB21277:
	str	r4, [sp, #340]
.LBE21277:
.LBE21282:
.LBE21301:
.LBB21302:
.LBB21262:
.LBB21251:
	str	r6, [sp, #328]
.LBE21251:
.LBE21262:
.LBE21302:
.LBB21303:
.LBB21283:
.LBB21271:
	str	r6, [sp, #336]
.LBE21271:
.LBE21283:
.LBE21303:
.LBB21304:
.LBB21290:
	strh	r0, [ip]	@ movhi
.LVL10230:
.LBE21290:
.LBE21304:
.LBB21305:
.LBI21305:
.LBB21306:
.LBE21306:
.LBE21305:
.LBB21308:
.LBB21220:
.LBB21205:
	str	r1, [sp, #276]
.LBE21205:
.LBE21220:
.LBE21308:
.LBB21309:
.LBB21263:
.LBB21252:
	str	r1, [sp, #316]
.LBE21252:
.LBE21263:
.LBE21309:
.LBB21310:
.LBB21311:
	add	r1, sp, #380
.LBE21311:
.LBE21310:
.LBB21314:
.LBB21221:
.LBB21212:
	str	r2, [sp, #280]
.LBE21212:
.LBE21221:
.LBE21314:
.LBB21315:
.LBB21246:
.LBB21240:
	str	r3, [sp, #308]
.LBE21240:
.LBE21246:
.LBE21315:
.LBB21316:
.LBB21264:
.LBB21258:
	str	r2, [sp, #320]
.LBE21258:
.LBE21264:
.LBE21316:
.LBB21317:
.LBB21312:
	strh	r2, [r1]	@ movhi
.LBE21312:
.LBE21317:
.LBB21318:
.LBB21319:
	add	r2, sp, #368
.LBE21319:
.LBE21318:
.LBB21322:
.LBB21284:
.LBB21280:
	str	r3, [sp, #348]
.LBE21280:
.LBE21284:
.LBE21322:
.LBB21323:
.LBB21320:
	strh	r3, [r2]	@ movhi
.LBE21320:
.LBE21323:
.LBB21324:
.LBB21307:
	mov	r3, #1
	add	r2, sp, #360
	strh	r3, [r2]	@ movhi
.LVL10231:
.LBE21307:
.LBE21324:
.LBB21325:
.LBI21318:
.LBB21321:
.LBE21321:
.LBE21325:
.LBB21326:
.LBI21326:
.LBB21327:
.LBE21327:
.LBE21326:
.LBB21330:
.LBB21222:
.LBB21215:
	ldr	r3, .L10357+72
.LBE21215:
.LBE21222:
.LBE21330:
.LBB21331:
.LBB21328:
	add	r2, sp, #372
.LVL10232:
.LBE21328:
.LBE21331:
.LBB21332:
.LBB21223:
.LBB21216:
	str	r3, [sp, #284]
.LBE21216:
.LBE21223:
.LBE21332:
.LBB21333:
.LBB21265:
.LBB21261:
	str	r3, [sp, #324]
.LBE21261:
.LBE21265:
.LBE21333:
.LBB21334:
.LBB21247:
.LBB21233:
	ldr	r3, .L10357+68
	str	r3, [sp, #292]
.LBE21233:
.LBE21247:
.LBE21334:
.LBB21335:
.LBB21285:
.LBB21274:
	str	r3, [sp, #332]
.LBE21274:
.LBE21285:
.LBE21335:
.LBB21336:
.LBB21224:
.LBB21208:
	ldr	r3, .L10357+52
	str	r3, [sp, #272]
.LBE21208:
.LBE21224:
.LBE21336:
.LBB21337:
.LBB21266:
.LBB21255:
	add	r3, r3, #32
	str	r3, [sp, #312]
.LBE21255:
.LBE21266:
.LBE21337:
.LBB21338:
.LBB21329:
	ldr	r3, .L10357+56
	strh	r3, [r2]	@ movhi
.LVL10233:
.LBE21329:
.LBE21338:
.LBB21339:
.LBI21310:
.LBB21313:
.L10044:
.LBE21313:
.LBE21339:
	ldr	r5, [sp, #100]
.LBB21340:
.LBB21341:
.LBB21342:
.LBB21343:
	mov	r4, #1
.LBE21343:
.LBE21342:
.LBE21341:
.LBE21340:
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL10234:
	mov	r3, r5
	vldr.32	s13, [r5, #656]
	vldr.32	s14, [r5, #660]
	vldr.32	s15, [r5, #664]
	vldr.32	s11, [r5, #668]
.LVL10235:
	vldr.32	s12, [r5, #672]
	ldr	lr, [r3, #684]	@ float
	add	r3, r3, #540
	ldrsb	r2, [r3]
.LVL10236:
.LBB21355:
.LBI21340:
.LBB21350:
.LBB21347:
.LBI21342:
.LBB21344:
.LBE21344:
.LBE21347:
	ldr	r1, .L10357+128
.LBE21350:
.LBE21355:
	ldrsb	r3, [r3, #1]
.LBB21356:
.LBB21351:
.LBB21348:
.LBB21345:
	ldr	ip, .L10357+124
.LBE21345:
.LBE21348:
.LBE21351:
.LBE21356:
	ldr	r6, [r5, #676]	@ float
	ldr	r5, [r5, #680]	@ float
.LBB21357:
.LBB21352:
.LBB21349:
.LBB21346:
	strb	r4, [ip, r2]
.LVL10237:
.LBE21346:
.LBE21349:
.LBE21352:
.LBE21357:
	mov	r0, #0
.LBB21358:
.LBB21353:
	add	r2, r1, r2, lsl #4
.LVL10238:
.LBE21353:
.LBE21358:
.LBB21359:
.LBB21360:
.LBB21361:
.LBB21362:
	strb	r4, [ip, r3]
.LBE21362:
.LBE21361:
	add	r3, r1, r3, lsl #4
.LBE21360:
.LBE21359:
	ldr	r1, [sp, #72]
.LBB21366:
.LBB21354:
	vstr.32	s13, [r2, #12]
	vstr.32	s14, [r2, #8]
	vstr.32	s15, [r2, #4]
	vstr.32	s11, [r2]
.LVL10239:
.LBE21354:
.LBE21366:
.LBB21367:
.LBI21359:
.LBB21365:
.LBB21364:
.LBI21361:
.LBB21363:
.LBE21363:
.LBE21364:
	vstr.32	s12, [r3, #12]
	str	r6, [r3, #8]	@ float
	str	r5, [r3, #4]	@ float
	str	lr, [r3]	@ float
.LVL10240:
.LBE21365:
.LBE21367:
	bl	C3D_TexBind
.LVL10241:
	ldr	r3, [sp, #68]
	mov	r0, r4
	cmp	r3, #2
	beq	.L10344
	ldr	r4, [sp, #72]
	mov	r1, r4
	bl	C3D_TexBind
.LVL10242:
	mov	r1, r4
	mov	r0, #2
	bl	C3D_TexBind
.LVL10243:
.L10046:
.LBB21368:
	mov	r4, #0
.LVL10244:
.L10047:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10245:
	mov	lr, r8
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10246:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r8, r8, #20
	str	r3, [ip]
.LVL10247:
	bne	.L10047
.LBE21368:
	ldr	r3, [sp, #68]
	cmp	r3, #2
	beq	.L10048
	mov	r1, #2
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10248:
	mov	r0, r10
	ldr	r1, [fp, #3608]
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10249:
	add	r3, r10, #20480
	mov	r0, #3
	ldrb	r1, [r3, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10250:
.L10049:
.LBB21369:
	mov	r4, #0
.LVL10251:
.L10050:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10252:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10253:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10254:
	bne	.L10050
.LVL10255:
.L10319:
.LBE21369:
.LBE21450:
.LBE21862:
.LBB21863:
.LBB21625:
.LBB21455:
	mov	r4, #0
	ldr	r3, .L10357+60
.LBE21455:
	ldr	r0, [fp, #3768]
.LBB21456:
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10256:
	str	r4, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10257:
.LBE21456:
	bl	C3D_BindProgram
.LVL10258:
	strb	r4, [r9, #3209]
.LVL10259:
	b	.L10040
.L10329:
.LBE21625:
.LBE21863:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	mov	r0, r10
	cmp	r3, #26
	ldr	r1, [sp, #64]
	beq	.L10345
.LVL10260:
	cmp	r3, #27
	beq	.L10346
	bl	drawProphecyBatch
.LVL10261:
	b	.L10040
.LVL10262:
.L10343:
.LBB21864:
.LBB21451:
.LBB21370:
.LBI21370:
.LBB21371:
.LBI21371:
.LBB21372:
.LBE21372:
.LBE21371:
.LBB21375:
.LBI21375:
.LBB21376:
.LBE21376:
.LBE21375:
.LBB21379:
.LBI21379:
.LBB21380:
.LBE21380:
.LBE21379:
.LBB21382:
.LBI21382:
.LBB21383:
.LBE21383:
.LBE21382:
.LBE21370:
.LBB21393:
.LBI21393:
.LBB21394:
.LBI21394:
.LBB21395:
.LBE21395:
.LBE21394:
.LBB21398:
.LBI21398:
.LBB21399:
.LBE21399:
.LBE21398:
.LBB21402:
.LBI21402:
.LBB21403:
.LBE21403:
.LBE21402:
.LBB21405:
.LBI21405:
.LBB21406:
.LBE21406:
.LBE21405:
.LBB21409:
.LBB21396:
	mvn	r3, #0
	str	r3, [sp, #304]
.LBE21396:
.LBE21409:
.LBB21410:
.LBB21407:
	ldr	r3, [sp, #68]
.LBE21407:
.LBE21410:
.LBE21393:
.LBB21416:
.LBB21417:
	add	r2, sp, #328
.LBE21417:
.LBE21416:
.LBB21420:
.LBB21411:
.LBB21404:
	str	r4, [sp, #300]
.LBE21404:
.LBE21411:
.LBB21412:
.LBB21408:
	str	r3, [sp, #308]
.LVL10263:
.LBE21408:
.LBE21412:
.LBE21420:
.LBB21421:
.LBI21416:
.LBB21418:
.LBE21418:
.LBE21421:
.LBB21422:
.LBB21386:
.LBB21373:
	str	r6, [sp, #288]
.LBE21373:
.LBE21386:
.LBE21422:
.LBB21423:
.LBB21413:
.LBB21397:
	str	r6, [sp, #296]
.LBE21397:
.LBE21413:
.LBE21423:
.LBB21424:
.LBB21419:
	strh	r3, [r2]	@ movhi
.LVL10264:
.LBE21419:
.LBE21424:
.LBB21425:
.LBI21425:
.LBB21426:
.LBE21426:
.LBE21425:
.LBB21428:
.LBB21387:
.LBB21381:
	mov	r3, #4
	str	r3, [sp, #280]
.LBE21381:
.LBE21387:
.LBB21388:
.LBB21374:
	mov	r3, #16
	str	r3, [sp, #276]
.LBE21374:
.LBE21388:
.LBE21428:
.LBB21429:
.LBB21427:
	mov	r3, #3
	add	r2, sp, #332
.LVL10265:
	strh	r3, [r2]	@ movhi
.LVL10266:
.LBE21427:
.LBE21429:
.LBB21430:
.LBI21430:
.LBB21431:
.LBE21431:
.LBE21430:
.LBB21434:
.LBB21435:
	mov	r3, #1
	add	r2, sp, #348
.LVL10267:
	strh	r3, [r2, #2]	@ movhi
.LBE21435:
.LBE21434:
.LBB21438:
.LBB21432:
	ldr	r3, [sp, #336]
.LBE21432:
.LBE21438:
	ldr	r4, [sp, #100]
.LVL10268:
.LBB21439:
.LBB21433:
	bic	r3, r3, #16711680
	bic	r3, r3, #53248
	orr	r3, r3, #8192
	str	r3, [sp, #336]
.LVL10269:
.LBE21433:
.LBE21439:
.LBB21440:
.LBI21434:
.LBB21436:
.LBE21436:
.LBE21440:
.LBB21441:
.LBB21389:
.LBB21377:
	ldr	r3, .L10357+64
.LBE21377:
.LBE21389:
.LBE21441:
	ldr	ip, [sp, #72]
.LBB21442:
.LBB21390:
.LBB21378:
	str	r3, [sp, #272]
.LBE21378:
.LBE21390:
.LBE21442:
.LBB21443:
.LBB21414:
.LBB21400:
	ldr	r3, .L10357+68
.LBE21400:
.LBE21414:
.LBE21443:
	add	lr, r4, #632
.LBB21444:
.LBB21415:
.LBB21401:
	str	r3, [sp, #292]
.LBE21401:
.LBE21415:
.LBE21444:
.LBB21445:
.LBB21391:
.LBB21384:
	ldr	r3, .L10357+72
.LBE21384:
.LBE21391:
.LBE21445:
.LBB21446:
.LBB21437:
	add	r2, r2, #2
.LBE21437:
.LBE21446:
.LBB21447:
.LBB21392:
.LBB21385:
	str	r3, [sp, #284]
.LBE21385:
.LBE21392:
.LBE21447:
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
.LVL10270:
	ldm	ip, {r0, r1}
	stm	lr, {r0, r1}
.LVL10271:
.LBB21448:
.LBI21448:
.LBB21449:
	ldr	r3, [r4, #644]
	orr	r3, r3, #6
	str	r3, [r4, #644]
.LVL10272:
	b	.L10044
.LVL10273:
.L10148:
.LBE21449:
.LBE21448:
.LBE21451:
.LBE21864:
.LBB21865:
.LBB21856:
.LBB21851:
.LBB21846:
.LBB21839:
.LBB21832:
.LBB21827:
.LBB21811:
.LBB21809:
.LBB21807:
	ldr	r3, .L10357+88
.LVL10274:
.L10007:
	ldrb	ip, [r5, #41]	@ zero_extendqisi2
	ldr	lr, .L10357+140
	cmp	ip, #0
	ldr	r1, .L10357+76
	movne	r1, lr
	ldr	ip, [r5, #24]
	str	r0, [sp, #4]
	str	r2, [sp]
	str	r1, [sp, #8]
	mov	r0, r6
.LVL10275:
	mov	r1, #160
	ldr	r2, .L10357+80
.LVL10276:
	str	ip, [sp, #12]
	bl	snprintf
.LVL10277:
	ldr	fp, [r5, #56]
.LVL10278:
.L10010:
.LBE21807:
.LBE21809:
.LBE21811:
.LBE21827:
.LBE21832:
.LBE21839:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10279:
	mov	r5, r0
.LVL10280:
	mov	r2, #40
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10281:
	bl	memset
.LVL10282:
	cmp	fp, #0
	cmpne	r5, fp
	bne	.L10347
.LVL10283:
.L10003:
	ldr	r3, [sp, #68]
	str	r5, [sp, #56]
	str	r3, [sp, #60]
	ldrh	r3, [r4, #8]
	ldr	r0, .L10357+84
	str	r3, [sp, #52]
	ldrh	r3, [r4, #10]
	str	r3, [sp, #48]
	ldrb	r3, [r4, #4]	@ zero_extendqisi2
	and	r3, r3, #15
	str	r3, [sp, #44]
	ldr	r3, [r4]
	vstr.64	d8, [sp, #24]
	vstr.64	d11, [sp, #16]
	vstr.64	d9, [sp, #8]
	vstr.64	d10, [sp]
	str	r3, [sp, #40]
	str	r7, [sp, #32]
	str	r6, [sp, #36]
	ldr	r3, [sp, #64]
	ldr	r2, [r9, #3512]
	ldr	r1, [r8, #348]
	bl	logInfo
.LVL10284:
.LBE21846:
	ldr	r3, [sp, #76]
	add	r7, r7, #1
.LVL10285:
	cmp	r7, r3
	bne	.L10028
	ldr	fp, [sp, #88]
	b	.L9993
.LVL10286:
.L10006:
.LBB21847:
.LBB21840:
.LBB21833:
.LBB21828:
.LBB21812:
.LBB21810:
.LBB21808:
	ldr	ip, .L10357+88
	cmp	r4, r1
	ldr	r3, .L10357+92
.LVL10287:
	moveq	r3, ip
	b	.L10007
.LVL10288:
.L10000:
.LBE21808:
.LBE21810:
.LBE21812:
.LBE21828:
	ldr	r3, .L10357+96
.LBE21833:
.LBE21840:
	mov	r2, #40
.LBB21841:
.LBB21834:
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
.LVL10289:
.LBE21834:
.LBE21841:
	ldr	r0, [sp, #68]
	mov	r1, #0
	bl	memset
.LVL10290:
	mov	r5, #0
	b	.L10003
.LVL10291:
.L10347:
	mov	r3, fp
	mov	r1, #40
	ldr	r2, .L10357+100
	ldr	r0, [sp, #68]
	bl	snprintf
.LVL10292:
	b	.L10003
.LVL10293:
.L10326:
.LBE21847:
.LBE21851:
.LBE21856:
.LBE21865:
.LBB21866:
.LBB21177:
.LBB21169:
	mov	r0, #1
	ldr	r2, [r5]
	strb	r0, [r3, #-1104]
	ldr	r1, [r4]
	ldr	r0, .L10357+104
	bl	logWarn
.LVL10294:
	b	.L10039
.L10325:
.LBE21169:
	mov	r0, #16384
	bl	CtrGpu_canWrapCommandBuffer
.LVL10295:
	cmp	r0, #0
	beq	.L10035
	mov	r0, r10
	bl	flushVertexCache
.LVL10296:
.LBB21170:
.LBI21170:
.LBB21171:
	mov	r3, #0
	str	r3, [r9, #3544]
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10036
	mov	r1, #1
	mov	r0, r10
	bl	reserveGxCommands.part.0.constprop.0
.LVL10297:
.L10036:
.LBE21171:
.LBE21170:
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	bls	.L10030
	mov	r0, #0
	bl	C3D_FrameSplit
.LVL10298:
	bl	CtrGpu_wrapCommandBuffer
.LVL10299:
	mov	r1, #0
	ldr	r2, [sp, #100]
	ldr	r3, [r2, #792]
	add	r3, r3, #1
	str	r3, [r2, #792]
.LBB21172:
	ldr	r3, [r9, #3424]
.LBE21172:
	strb	r1, [r9, #3540]
.LBB21173:
	cmp	r3, r1
.LBE21173:
	strb	r1, [r9, #3552]
.LBB21174:
.LVL10300:
	beq	.L10037
	ldr	r2, [r9, #3420]
	add	r3, r3, r3, lsl #5
	add	r3, r2, r3, lsl #3
.LVL10301:
.L10038:
	strb	r1, [r2, #41]
	add	r2, r2, #264
	cmp	r3, r2
	bne	.L10038
.L10037:
.LBE21174:
.LVL10302:
.LBB21175:
.LBI21175:
.LBB21176:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10030
	mov	r0, r10
	bl	applyAllState
.LVL10303:
	b	.L10030
.LVL10304:
.L10328:
.LBE21176:
.LBE21175:
.LBE21177:
.LBE21866:
.LBB21867:
.LBI21453:
.LBB21626:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10305:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
	add	r0, r10, #15808
	lsrne	r3, r3, #5
.LVL10306:
.LBB21457:
.LBI21457:
.LBB21458:
.LBE21458:
.LBE21457:
	add	r0, r0, #56
.LBB21463:
.LBB21459:
	cmp	r1, r0
	moveq	r2, #0
	andne	r2, r3, #1
	add	r7, sp, #272
.LBE21459:
.LBE21463:
.LBB21464:
	mov	r5, #0
.LBE21464:
.LBB21477:
.LBB21478:
	mov	r4, r7
.LBE21478:
.LBE21477:
.LBB21480:
.LBB21460:
	ldr	lr, [r1, #12]
	rsb	r2, r2, #0
	bic	lr, lr, #6
	and	r2, r2, #6
.LBE21460:
.LBE21480:
	ldr	ip, [r8, #2324]
.LBB21481:
.LBB21461:
	orr	r2, r2, lr
.LBE21461:
.LBE21481:
	ldr	r0, [r8, #2328]
.LBB21482:
.LBB21462:
	str	r2, [r1, #12]
.LVL10307:
.LBE21462:
.LBE21482:
.LBB21483:
.LBI21483:
.LBB21484:
	ldr	r2, [ip, #12]
	rsb	r3, r3, #0
.LVL10308:
	and	r3, r3, #6
.LVL10309:
	bic	r2, r2, #6
	orr	r2, r2, r3
	str	r2, [ip, #12]
.LVL10310:
.LBE21484:
.LBE21483:
.LBB21485:
.LBI21477:
.LBB21479:
	ldr	r2, [r0, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r0, #12]
.LVL10311:
.LBE21479:
.LBE21485:
.LBB21486:
.LBB21465:
.LBB21466:
	str	r1, [sp, #72]
	str	r6, [sp, #76]
.LVL10312:
.L10054:
.LBE21466:
.LBE21465:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10313:
	mov	lr, r6
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21472:
.LBB21467:
	ldr	r2, .L10357+108
.LBE21467:
.LBE21472:
	str	r3, [lr]
.LBB21473:
.LBI21465:
.LBB21468:
	mov	r3, #0
.LBE21468:
.LBE21473:
	add	r4, r4, #20
.LBB21474:
.LBB21469:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21469:
.LBE21474:
	add	r5, r5, #1
.LVL10314:
	cmp	r5, #6
.LBB21475:
.LBB21470:
	strd	r2, [r4, #-8]
.LBE21470:
.LBE21475:
	add	r6, r6, #20
.LBB21476:
.LBB21471:
	str	r3, [r4, #-12]
.LBE21471:
.LBE21476:
.LVL10315:
	bne	.L10054
.LBE21486:
	ldrb	r2, [r8, #2320]	@ zero_extendqisi2
	ldrb	r3, [r8, #2396]	@ zero_extendqisi2
	cmp	r2, #1
	ldr	r1, [sp, #72]
	ldr	r6, [sp, #76]
	lsl	r3, r3, #24
.LVL10316:
	beq	.L10348
	cmp	r2, #4
	beq	.L10349
.LVL10317:
.LBB21487:
.LBI21487:
.LBB21488:
.LBE21488:
.LBE21487:
.LBB21490:
.LBB21491:
	mov	r2, #95
.LBE21491:
.LBE21490:
.LBB21494:
.LBB21495:
	str	r3, [sp, #344]
.LBE21495:
.LBE21494:
.LBB21497:
.LBB21498:
	mov	r3, #1
.LVL10318:
.LBE21498:
.LBE21497:
.LBB21501:
.LBB21492:
	add	r0, sp, #312
	strh	r2, [r0]	@ movhi
.LBE21492:
.LBE21501:
.LBB21502:
.LBB21499:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE21499:
.LBE21502:
.LBB21503:
.LBB21504:
	add	r2, sp, #340
	strh	r3, [r2]	@ movhi
.LBE21504:
.LBE21503:
.LBB21506:
.LBB21507:
	mov	r3, #239
	add	r2, sp, #332
	strh	r3, [r2]	@ movhi
.LBE21507:
.LBE21506:
.LBB21509:
.LBB21510:
	ldr	r3, [sp, #296]
.LBE21510:
.LBE21509:
.LBB21513:
.LBB21514:
	add	r0, sp, #316
.LBE21514:
.LBE21513:
.LBB21520:
.LBB21511:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #512
	str	r3, [sp, #296]
.LBE21511:
.LBE21520:
.LBB21521:
.LBB21515:
	add	r3, sp, #316
	ldrh	r2, [r3]
.LBE21515:
.LBE21521:
.LBB21522:
.LBB21523:
	add	r3, sp, #336
	ldrh	r3, [r3]
.LBE21523:
.LBE21522:
.LBB21528:
.LBB21516:
	bic	r2, r2, #4032
	bic	r2, r2, #15
.LBE21516:
.LBE21528:
.LBB21529:
.LBB21524:
	bic	r3, r3, #4048
.LBE21524:
.LBE21529:
.LBB21530:
.LBB21517:
	orr	r2, r2, #48
.LBE21517:
.LBE21530:
.LBB21531:
.LBB21525:
	bic	r3, r3, #15
.LBE21525:
.LBE21531:
.LBB21532:
.LBB21518:
	strh	r2, [r0]	@ movhi
.LBE21518:
.LBE21532:
.LBB21533:
.LBB21526:
	orr	r3, r3, #32
	add	r2, sp, #336
	strh	r3, [r2]	@ movhi
.LBE21526:
.LBE21533:
.LBB21534:
.LBB21489:
	ldr	r3, .L10357+112
	str	r3, [sp, #272]
.LVL10319:
.LBE21489:
.LBE21534:
.LBB21535:
.LBI21535:
.LBB21536:
	ldr	r3, .L10357+160
	str	r3, [sp, #280]
.LVL10320:
.LBE21536:
.LBE21535:
.LBB21537:
.LBI21537:
.LBB21538:
.LBE21538:
.LBE21537:
.LBB21540:
.LBI21509:
.LBB21512:
.LBE21512:
.LBE21540:
.LBB21541:
.LBI21541:
.LBB21542:
.LBE21542:
.LBE21541:
.LBB21544:
.LBB21539:
	ldr	r3, .L10357+116
	str	r3, [sp, #292]
.LBE21539:
.LBE21544:
.LBB21545:
.LBB21543:
	ldr	r3, .L10357+120
	str	r3, [sp, #300]
.LVL10321:
.LBE21543:
.LBE21545:
.LBB21546:
.LBI21490:
.LBB21493:
.LBE21493:
.LBE21546:
.LBB21547:
.LBI21513:
.LBB21519:
.LBE21519:
.LBE21547:
.LBB21548:
.LBI21497:
.LBB21500:
.LBE21500:
.LBE21548:
.LBB21549:
.LBI21506:
.LBB21508:
.LBE21508:
.LBE21549:
.LBB21550:
.LBI21522:
.LBB21527:
.LBE21527:
.LBE21550:
.LBB21551:
.LBI21503:
.LBB21505:
.LBE21505:
.LBE21551:
.LBB21552:
.LBI21494:
.LBB21496:
.L10056:
.LBE21496:
.LBE21552:
	ldr	r0, [r8, #2312]
	str	r1, [sp, #68]
	bl	C3D_BindProgram
.LVL10322:
.LBB21553:
.LBB21554:
.LBB21555:
.LBB21556:
.LBB21557:
.LBB21558:
	mov	lr, #1
.LBE21558:
.LBE21557:
.LBE21556:
.LBE21555:
	add	r0, r10, #22784
	ldrsb	r3, [r0, #12]
	ldr	ip, .L10357+124
	ldr	r2, .L10357+128
	ldr	r1, [sp, #68]
	add	ip, r3, ip
	add	r2, r2, r3, lsl #4
	add	r3, r0, #28
	add	r0, r0, #92
.LVL10323:
.L10058:
	vldr.32	s14, [r3]
	vldr.32	s15, [r3, #4]
	ldr	r5, [r3, #8]	@ float
	ldr	r4, [r3, #12]	@ float
.LVL10324:
.LBB21565:
.LBI21555:
.LBB21563:
.LBB21561:
.LBI21557:
.LBB21559:
.LBE21559:
.LBE21561:
.LBE21563:
.LBE21565:
.LBE21554:
	add	r3, r3, #16
.LVL10325:
	cmp	r3, r0
.LBB21567:
.LBB21566:
.LBB21564:
	vstr.32	s14, [r2, #12]
	vstr.32	s15, [r2, #8]
	str	r5, [r2, #4]	@ float
.LBB21562:
.LBB21560:
	strb	lr, [ip], #1
.LVL10326:
.LBE21560:
.LBE21562:
	str	r4, [r2], #16	@ float
.LVL10327:
.LBE21564:
.LBE21566:
.LBE21567:
	bne	.L10058
.LBE21553:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10328:
	mov	r0, #1
	ldr	r1, [r8, #2324]
	bl	C3D_TexBind
.LVL10329:
	mov	r0, #2
	ldr	r1, [r8, #2328]
	bl	C3D_TexBind
.LVL10330:
.LBB21568:
	mov	r4, #0
.LVL10331:
.L10059:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10332:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10333:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10334:
	bne	.L10059
.LBE21568:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10060
.LVL10335:
.LBB21569:
.LBI21569:
.LBB21570:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10060
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10350
.LVL10336:
.L10060:
.LBE21570:
.LBE21569:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10337:
.L10061:
.LBB21571:
	mov	r4, #0
.LVL10338:
.L10062:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10339:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10340:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10341:
	bne	.L10062
	b	.L10319
.LVL10342:
.L10048:
.LBE21571:
.LBE21626:
.LBE21867:
.LBB21868:
.LBB21452:
	mov	r5, #1
	mov	r2, r4
	mov	r4, #0
.LVL10343:
	mov	r3, #7
	mov	r1, r4
	mov	r0, r4
	strd	r4, [sp]
	bl	C3D_AlphaBlend
.LVL10344:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10345:
	mov	r2, r5
	mov	r3, r4
	mov	r1, r4
	mov	r0, r4
	str	r4, [sp, #4]
	str	r5, [sp]
	bl	C3D_AlphaBlend
.LVL10346:
	b	.L10049
.LVL10347:
.L10344:
	add	r1, r10, #29184
	add	r1, r1, #120
	bl	C3D_TexBind
.LVL10348:
	b	.L10046
.LVL10349:
.L10151:
.LBE21452:
.LBE21868:
.LBB21869:
.LBB21857:
.LBB21852:
.LBB21848:
.LBB21842:
.LBB21835:
.LBB21829:
.LBB21824:
.LBB21819:
	mov	r0, #120
	mov	fp, #0
.LVL10350:
.L10015:
	ldrb	r2, [r5, #22]	@ zero_extendqisi2
.LVL10351:
	add	r3, r5, fp
	ldrb	ip, [r3, #76]	@ zero_extendqisi2
	ldrb	lr, [r5, #20]	@ zero_extendqisi2
	ldr	r3, .L10357+140
	cmp	r2, #0
	ldr	r1, .L10357+144
	moveq	r1, r3
	cmp	lr, #0
	ldr	r2, .L10357+148
	moveq	r2, r3
	cmp	ip, #0
	ldr	lr, .L10357+152
	movne	lr, r3
	ldmib	r5, {r3, ip}
	str	lr, [sp, #84]
	ldr	lr, [r5, #84]
	str	lr, [sp, #36]
	ldrsh	lr, [r5, #14]
	str	lr, [sp, #32]
	ldrsh	lr, [r5, #12]
	str	lr, [sp, #28]
	ldrsh	lr, [r5, #18]
	str	lr, [sp, #24]
	ldrsh	lr, [r5, #16]
	str	r0, [sp, #4]
	str	lr, [sp, #20]
	ldr	lr, [sp, #84]
	str	r1, [sp, #8]
	str	r2, [sp, #12]
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L10357+156
	str	ip, [sp]
	str	lr, [sp, #16]
	add	r5, r5, fp, lsl #2
.LVL10352:
	bl	snprintf
.LVL10353:
	ldr	fp, [r5, #92]
.LVL10354:
	b	.L10010
.LVL10355:
.L10348:
.LBE21819:
.LBE21824:
.LBE21829:
.LBE21835:
.LBE21842:
.LBE21848:
.LBE21852:
.LBE21857:
.LBE21869:
.LBB21870:
.LBB21627:
.LBB21572:
.LBI21572:
.LBB21573:
.LBE21573:
.LBE21572:
.LBB21575:
.LBI21575:
.LBB21576:
.LBE21576:
.LBE21575:
.LBB21579:
.LBI21579:
.LBB21580:
.LBE21580:
.LBE21579:
.LBB21582:
.LBB21583:
	str	r3, [sp, #304]
.LBE21583:
.LBE21582:
.LBB21585:
.LBB21577:
	ldr	r3, [sp, #276]
.LVL10356:
.LBE21577:
.LBE21585:
.LBB21586:
.LBB21587:
	add	r2, sp, #296
.LBE21587:
.LBE21586:
.LBB21590:
.LBB21578:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #276]
.LBE21578:
.LBE21590:
.LBB21591:
.LBB21588:
	add	r3, sp, #296
	ldrh	r3, [r3]
	bic	r3, r3, #4048
	bic	r3, r3, #15
	orr	r3, r3, #32
	strh	r3, [r2]	@ movhi
.LBE21588:
.LBE21591:
.LBB21592:
.LBB21581:
	ldr	r3, .L10357+160
	str	r3, [sp, #280]
.LVL10357:
.LBE21581:
.LBE21592:
.LBB21593:
.LBI21593:
.LBB21594:
.LBE21594:
.LBE21593:
.LBB21596:
.LBB21597:
	str	r3, [sp, #300]
.LBE21597:
.LBE21596:
.LBB21599:
.LBB21574:
	ldr	r3, .L10357+164
	str	r3, [sp, #272]
.LBE21574:
.LBE21599:
.LBB21600:
.LBB21595:
	ldr	r3, .L10357+168
	str	r3, [sp, #292]
.LVL10358:
.LBE21595:
.LBE21600:
.LBB21601:
.LBI21586:
.LBB21589:
.LBE21589:
.LBE21601:
.LBB21602:
.LBI21596:
.LBB21598:
.LBE21598:
.LBE21602:
.LBB21603:
.LBI21582:
.LBB21584:
	b	.L10056
.LVL10359:
.L10330:
.LBE21584:
.LBE21603:
.LBE21627:
.LBE21870:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawShoujoBatch
.LVL10360:
	b	.L10040
.L10331:
.LVL10361:
.LBB21871:
.LBI21871:
.LBB21872:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r6, [fp, #3644]
.LVL10362:
	cmp	r3, #0
	beq	.L10068
.LVL10363:
	cmp	r3, #2
	bne	.L10070
.LVL10364:
.L10069:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r6, r3
	movne	r3, #6
	moveq	r3, #0
.L10071:
.LVL10365:
.LBB21873:
.LBI21873:
.LBB21874:
.LBE21874:
.LBE21873:
.LBB21876:
	mov	r5, #0
	add	r2, sp, #272
.LBE21876:
.LBB21885:
.LBB21875:
	mov	r4, r2
	str	r2, [sp, #72]
	ldr	r2, [r6, #12]
	add	r7, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r7, [sp, #68]
	str	r3, [r6, #12]
.LVL10366:
.LBE21875:
.LBE21885:
.LBB21886:
.L10072:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10367:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21877:
.LBB21878:
	ldr	r2, .L10359+4
.LBE21878:
.LBE21877:
	str	r3, [lr]
.LBB21882:
.LBI21877:
.LBB21879:
	mov	r3, #0
.LBE21879:
.LBE21882:
	add	r4, r4, #20
.LBB21883:
.LBB21880:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21880:
.LBE21883:
	add	r5, r5, #1
.LVL10368:
	cmp	r5, #6
.LBB21884:
.LBB21881:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE21881:
.LBE21884:
.LVL10369:
	bne	.L10072
.LBE21886:
.LVL10370:
.LBB21887:
.LBI21887:
.LBB21888:
.LBE21888:
.LBE21887:
.LBB21891:
.LBB21889:
	ldr	r3, .L10359+8
.LBE21889:
.LBE21891:
	ldr	r0, [r8, #2312]
.LBB21892:
.LBB21890:
	str	r3, [sp, #272]
.LVL10371:
.LBE21890:
.LBE21892:
.LBB21893:
.LBI21893:
.LBB21894:
	ldr	r3, .L10359+12
	str	r3, [sp, #280]
.LVL10372:
.LBE21894:
.LBE21893:
	bl	C3D_BindProgram
.LVL10373:
.LBB21895:
	mov	ip, #0
.LBB21896:
.LBB21897:
.LBB21898:
.LBB21899:
.LBB21900:
	mov	lr, #1
.LBE21900:
.LBE21899:
.LBE21898:
.LBE21897:
	add	r3, r10, #22784
	ldrsb	r3, [r3, #12]
	ldr	r0, .L10359+16
	ldr	r2, .L10359+20
	add	r0, r3, r0
	add	r2, r2, r3, lsl #4
.LVL10374:
.L10073:
	and	r3, ip, #1
	add	r3, r10, r3, lsl #4
	add	r3, r3, #22528
	ldr	r5, [r3, #116]	@ float
	ldr	r4, [r3, #120]	@ float
	ldr	r1, [r3, #124]	@ float
.LBE21896:
	add	ip, ip, #1
.LVL10375:
.LBB21907:
	ldr	r3, [r3, #128]	@ float
.LBE21907:
	cmp	ip, #4
.LBB21908:
.LVL10376:
.LBB21906:
.LBI21897:
.LBB21905:
.LBB21903:
.LBI21899:
.LBB21901:
.LBE21901:
.LBE21903:
	str	r5, [r2, #12]	@ float
	str	r4, [r2, #8]	@ float
	str	r1, [r2, #4]	@ float
.LBB21904:
.LBB21902:
	strb	lr, [r0], #1
.LVL10377:
.LBE21902:
.LBE21904:
	str	r3, [r2], #16	@ float
.LVL10378:
.LBE21905:
.LBE21906:
.LBE21908:
	bne	.L10073
.LBE21895:
.LBB21909:
	mov	r4, #0
.LBE21909:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10379:
	mov	r1, r6
	mov	r0, #1
	bl	C3D_TexBind
.LVL10380:
.LBB21910:
	ldr	r5, [sp, #72]
.LVL10381:
.L10074:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10382:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10383:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10384:
	bne	.L10074
.LBE21910:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10075
.LVL10385:
.LBB21911:
.LBI21911:
.LBB21912:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10075
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10351
.LVL10386:
.L10075:
.LBE21912:
.LBE21911:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10387:
.L10076:
.LBB21913:
	mov	r4, #0
.LVL10388:
.L10077:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10389:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10390:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10391:
	bne	.L10077
	b	.L10320
.LVL10392:
.L10068:
.LBE21913:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10069
.LVL10393:
.L10070:
.LBE21872:
.LBE21871:
.LBB21917:
.LBB21628:
.LBB21604:
	mov	r3, #0
	b	.L10071
.LVL10394:
.L10333:
.LBE21604:
.LBE21628:
.LBE21917:
.LBB21918:
.LBI21918:
.LBB21919:
.LBB21920:
	mov	r7, r4
	add	r2, sp, #272
.LBE21920:
	mov	r4, r2
.LBB21929:
.LBB21921:
.LBB21922:
	mov	r5, r7
	add	r3, sp, #152
.LBE21922:
.LBE21921:
.LBE21929:
	ldr	r6, [fp, #3644]
.LVL10395:
.LBB21930:
	str	r3, [sp, #76]
	str	r2, [sp, #72]
.LBE21930:
	str	r3, [sp, #68]
.LVL10396:
.L10089:
.LBB21931:
	mov	r0, r7
	bl	C3D_GetTexEnv
.LVL10397:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r4, r4, #20
	str	r3, [lr]
.LBB21926:
.LBI21921:
.LBB21923:
	ldr	r3, .L10359+4
.LBE21923:
.LBE21926:
	add	r7, r7, #1
.LVL10398:
.LBB21927:
.LBB21924:
	str	r3, [r4, #-20]
	mvn	r3, #0
.LBE21924:
.LBE21927:
	cmp	r7, #6
.LBB21928:
.LBB21925:
	stmdb	r4, {r3, r5}
	str	r5, [r4, #-16]
	str	r5, [r4, #-12]
.LBE21925:
.LBE21928:
.LVL10399:
	bne	.L10089
.LBE21931:
	ldrb	r7, [r8, #2401]	@ zero_extendqisi2
.LVL10400:
	cmp	r7, #1
	beq	.L10352
	cmp	r7, #2
	str	r5, [sp]
	beq	.L10353
.LVL10401:
.LBB21932:
.LBI21932:
.LBB21933:
.LBE21933:
.LBE21932:
.LBB21936:
.LBI21936:
.LBB21937:
	mov	r4, #1
.LBE21937:
.LBE21936:
	mov	r1, #0
.LBB21940:
.LBB21934:
	ldr	r3, .L10359+24
.LBE21934:
.LBE21940:
.LBB21941:
.LBB21938:
	add	r0, sp, #280
.LBE21938:
.LBE21941:
	mov	r2, #4
.LBB21942:
.LBB21935:
	str	r3, [sp, #272]
.LBE21935:
.LBE21942:
	str	r4, [sp, #4]
	mov	r3, #2
.LBB21943:
.LBB21939:
	strh	r4, [r0]	@ movhi
.LVL10402:
.LBE21939:
.LBE21943:
	mov	r0, r1
	bl	C3D_AlphaBlend
.LVL10403:
	ldr	r6, [sp, #100]
.LVL10404:
	add	r5, r10, #22784
	ldr	r0, [r6, #536]
	bl	C3D_BindProgram
.LVL10405:
.LBB21944:
.LBB21945:
	mov	r1, #1065353216
	mov	r2, #0
.LBE21945:
.LBE21944:
	add	ip, r6, #540
	ldrsb	ip, [ip]
.LVL10406:
.LBB21955:
.LBI21944:
.LBB21952:
.LBB21946:
.LBI21946:
.LBB21947:
.LBE21947:
.LBE21946:
	ldr	r3, .L10359+20
.LBB21950:
.LBB21948:
	ldr	lr, .L10359+16
.LBE21948:
.LBE21950:
	add	r3, r3, ip, lsl #4
.LBE21952:
.LBE21955:
	mov	r0, #0
.LBB21956:
.LBB21953:
	str	r1, [r3, #12]	@ float
	str	r1, [r3, #8]	@ float
.LBE21953:
.LBE21956:
	add	r1, r5, #112
.LBB21957:
.LBB21954:
.LBB21951:
.LBB21949:
	strb	r4, [lr, ip]
.LVL10407:
.LBE21949:
.LBE21951:
	str	r2, [r3, #4]	@ float
	str	r2, [r3]	@ float
.LVL10408:
.LBE21954:
.LBE21957:
	bl	C3D_TexBind
.LVL10409:
	mov	r0, r4
	add	r1, r5, #136
	bl	C3D_TexBind
.LVL10410:
.L10093:
.LBB21958:
	mov	r4, #0
	ldr	r5, [sp, #72]
.LVL10411:
.L10095:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10412:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10413:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10414:
	bne	.L10095
.LBE21958:
.LBB21959:
	mov	r4, #0
.LVL10415:
.LBE21959:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10416:
.LBB21960:
	ldr	r5, [sp, #76]
.LVL10417:
.L10096:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10418:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10419:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10420:
	bne	.L10096
.LBE21960:
	cmp	r7, #2
	beq	.L10097
.LVL10421:
.LBB21961:
	mov	r1, #0
	ldr	r3, .L10359+28
.LBE21961:
	ldr	r0, [fp, #3768]
.LBB21962:
	str	r1, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10422:
	str	r1, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10423:
.LBE21962:
	bl	C3D_BindProgram
.LVL10424:
.L10097:
	ldrb	r3, [r8, #2401]	@ zero_extendqisi2
	cmp	r3, #1
	beq	.L10098
	mov	r0, r10
	bl	applyBlend
.LVL10425:
.L10098:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L10040
.L10332:
.LBE21919:
.LBE21918:
.LVL10426:
.LBB22045:
.LBI22045:
.LBB22046:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10427:
	cmp	r3, #0
	beq	.L10079
.LVL10428:
	cmp	r3, #2
	bne	.L10081
.LVL10429:
.L10080:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r1, r3
	movne	r3, #6
	moveq	r3, #0
.L10082:
.LVL10430:
.LBB22047:
.LBI22047:
.LBB22048:
	add	r7, sp, #272
.LBE22048:
.LBE22047:
.LBB22050:
	mov	r5, #0
.LBE22050:
.LBB22059:
.LBB22049:
	mov	r4, r7
	ldr	r2, [r1, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r1, #12]
.LVL10431:
.LBE22049:
.LBE22059:
.LBB22060:
.L10083:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10432:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB22051:
.LBB22052:
	ldr	r2, .L10359+4
.LBE22052:
.LBE22051:
	str	r3, [lr]
.LBB22056:
.LBI22051:
.LBB22053:
	mov	r3, #0
.LBE22053:
.LBE22056:
	add	r4, r4, #20
.LBB22057:
.LBB22054:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE22054:
.LBE22057:
	add	r5, r5, #1
.LVL10433:
	cmp	r5, #6
.LBB22058:
.LBB22055:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE22055:
.LBE22058:
.LVL10434:
	bne	.L10083
.LBE22060:
.LVL10435:
.LBB22061:
.LBI22061:
.LBB22062:
.LBE22062:
.LBE22061:
.LBB22064:
.LBI22064:
.LBB22065:
.LBE22065:
.LBE22064:
.LBB22067:
.LBI22067:
.LBB22068:
.LBE22068:
.LBE22067:
.LBB22071:
.LBB22072:
	mov	r1, #62
.LBE22072:
.LBE22071:
.LBB22075:
.LBB22069:
	mov	r3, #2
.LBE22069:
.LBE22075:
.LBB22076:
.LBB22077:
	mov	r2, #253
.LBE22077:
.LBE22076:
.LBB22080:
.LBB22073:
	add	r0, sp, #292
	strh	r1, [r0]	@ movhi
.LBE22073:
.LBE22080:
.LBB22081:
.LBB22070:
	add	r1, sp, #288
	strh	r3, [r1]	@ movhi
.LVL10436:
.LBE22070:
.LBE22081:
.LBB22082:
.LBB22083:
	add	r1, sp, #308
	strh	r3, [r1]	@ movhi
.LBE22083:
.LBE22082:
.LBB22085:
.LBB22078:
	add	r1, sp, #312
	strh	r2, [r1]	@ movhi
.LBE22078:
.LBE22085:
.LBB22086:
.LBB22087:
	add	r1, sp, #372
	strh	r2, [r1, #2]	@ movhi
.LBE22087:
.LBE22086:
.LBB22090:
.LBB22091:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE22091:
.LBE22090:
.LBB22093:
.LBB22094:
	add	r2, sp, #328
	strh	r3, [r2]	@ movhi
.LBE22094:
.LBE22093:
.LBB22096:
.LBB22097:
	mov	r3, #5
	add	r2, sp, #300
	strh	r3, [r2]	@ movhi
.LBE22097:
.LBE22096:
.LBB22099:
.LBB22100:
	ldr	r3, [sp, #336]
.LBE22100:
.LBE22099:
.LBB22103:
	mov	r4, #0
.LBE22103:
.LBB22104:
.LBB22101:
	bic	r3, r3, #16449536
	bic	r3, r3, #53248
	orr	r3, r3, #270336
	str	r3, [sp, #336]
.LBE22101:
.LBE22104:
.LBB22105:
.LBB22106:
	ldr	r3, [sp, #376]
.LBE22106:
.LBE22105:
.LBB22109:
.LBB22088:
	add	r1, r1, #2
.LBE22088:
.LBE22109:
.LBB22110:
.LBB22107:
	bic	r3, r3, #16646144
	bic	r3, r3, #61440
	orr	r3, r3, #65536
	str	r3, [sp, #376]
.LBE22107:
.LBE22110:
.LBB22111:
.LBB22112:
	ldr	r3, [sp, #356]
	and	r3, r3, #-16777216
	orr	r3, r3, #25088
	str	r3, [sp, #356]
.LBE22112:
.LBE22111:
.LBB22114:
.LBB22115:
	ldr	r3, .L10359+32
	str	r3, [sp, #340]
.LBE22115:
.LBE22114:
.LBB22117:
.LBB22118:
	str	r3, [sp, #348]
.LBE22118:
.LBE22117:
.LBB22120:
.LBB22063:
	ldr	r3, .L10359+36
	str	r3, [sp, #272]
.LVL10437:
.LBE22063:
.LBE22120:
.LBB22121:
.LBB22066:
	ldr	r3, .L10359+40
	str	r3, [sp, #280]
.LVL10438:
.LBE22066:
.LBE22121:
.LBB22122:
.LBI22122:
.LBB22123:
	ldr	r3, [r8, #2284]
	str	r3, [sp, #284]
.LVL10439:
.LBE22123:
.LBE22122:
.LBB22124:
.LBI22071:
.LBB22074:
.LBE22074:
.LBE22124:
.LBB22125:
.LBI22096:
.LBB22098:
.LBE22098:
.LBE22125:
.LBB22126:
.LBI22082:
.LBB22084:
.LBE22084:
.LBE22126:
.LBB22127:
.LBI22127:
.LBB22128:
	ldr	r3, [r8, #2288]
	str	r3, [sp, #304]
.LVL10440:
.LBE22128:
.LBE22127:
.LBB22129:
.LBI22076:
.LBB22079:
.LBE22079:
.LBE22129:
.LBB22130:
.LBI22090:
.LBB22092:
.LBE22092:
.LBE22130:
.LBB22131:
.LBI22093:
.LBB22095:
.LBE22095:
.LBE22131:
.LBB22132:
.LBI22132:
.LBB22133:
.LBE22133:
.LBE22132:
.LBB22135:
.LBI22114:
.LBB22116:
.LBE22116:
.LBE22135:
.LBB22136:
.LBI22117:
.LBB22119:
.LBE22119:
.LBE22136:
.LBB22137:
.LBI22099:
.LBB22102:
.LBE22102:
.LBE22137:
.LBB22138:
.LBI22138:
.LBB22139:
.LBE22139:
.LBE22138:
.LBB22141:
.LBI22111:
.LBB22113:
.LBE22113:
.LBE22141:
.LBB22142:
.LBI22142:
.LBB22143:
.LBE22143:
.LBE22142:
.LBB22145:
.LBB22134:
	ldr	r3, .L10359+44
	str	r3, [sp, #332]
.LBE22134:
.LBE22145:
.LBB22146:
.LBB22140:
	add	r3, r3, #3552
	add	r3, r3, #4
	str	r3, [sp, #352]
.LBE22140:
.LBE22146:
.LBB22147:
.LBB22144:
	ldr	r3, .L10359+48
	str	r3, [sp, #360]
.LVL10441:
.LBE22144:
.LBE22147:
.LBB22148:
.LBI22148:
.LBB22149:
.LBE22149:
.LBE22148:
.LBB22151:
.LBI22151:
.LBB22152:
	ldr	r3, [r8, #2292]
	str	r3, [sp, #364]
.LVL10442:
.LBE22152:
.LBE22151:
.LBB22153:
.LBI22153:
.LBB22154:
.LBE22154:
.LBE22153:
.LBB22156:
.LBI22086:
.LBB22089:
.LBE22089:
.LBE22156:
.LBB22157:
.LBI22105:
.LBB22108:
.LBE22108:
.LBE22157:
.LBB22158:
.LBB22150:
	ldr	r3, .L10359+52
	str	r3, [sp, #370]	@ unaligned
.LBE22150:
.LBE22158:
.LBB22159:
.LBB22155:
	ldr	r3, .L10359+12
	str	r3, [sp, #380]
.LVL10443:
.LBE22155:
.LBE22159:
.LBB22160:
.L10084:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10444:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10445:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10446:
	bne	.L10084
.LBE22160:
	mov	r1, #1
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10447:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10085
.LVL10448:
.LBB22161:
.LBI22161:
.LBB22162:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10085
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10354
.LVL10449:
.L10085:
.LBE22162:
.LBE22161:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10450:
.L10086:
	mov	r0, #3
	ldrb	r1, [r8, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10451:
.LBB22163:
	mov	r4, #0
.LVL10452:
.L10087:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10453:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10454:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10455:
	bne	.L10087
	b	.L10098
.LVL10456:
.L10349:
.LBE22163:
.LBE22046:
.LBE22045:
.LBB22166:
.LBB21629:
.LBB21605:
.LBI21605:
.LBB21606:
.LBE21606:
.LBE21605:
.LBB21608:
.LBB21609:
	ldr	r3, [sp, #296]
.LVL10457:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #296]
.LVL10458:
.LBE21609:
.LBE21608:
.LBB21611:
.LBB21612:
	ldr	r3, .L10359+12
	str	r3, [sp, #280]
.LBE21612:
.LBE21611:
.LBB21614:
.LBB21615:
	str	r3, [sp, #300]
.LBE21615:
.LBE21614:
.LBB21617:
.LBB21607:
	ldr	r3, .L10359+56
	str	r3, [sp, #272]
.LVL10459:
.LBE21607:
.LBE21617:
.LBB21618:
.LBI21611:
.LBB21613:
.LBE21613:
.LBE21618:
.LBB21619:
.LBI21619:
.LBB21620:
.LBE21620:
.LBE21619:
.LBB21622:
.LBI21608:
.LBB21610:
.LBE21610:
.LBE21622:
.LBB21623:
.LBI21614:
.LBB21616:
.LBE21616:
.LBE21623:
.LBB21624:
.LBB21621:
	ldr	r3, .L10359+60
	str	r3, [sp, #292]
	b	.L10056
.LVL10460:
.L10350:
.LBE21621:
.LBE21624:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10461:
	b	.L10061
.LVL10462:
.L10346:
.LBE21629:
.LBE22166:
	bl	drawHologramBatch
.LVL10463:
	b	.L10040
.LVL10464:
.L10345:
	bl	drawTexScrollBatch
.LVL10465:
	b	.L10040
.LVL10466:
.L10339:
.LBB22167:
.LBB21858:
.LBB21853:
.LBB21849:
.LBB21843:
.LBB21836:
.LBB21830:
.LBB21825:
.LBB21820:
	mov	r0, #121
	mov	fp, #1
	b	.L10015
.LVL10467:
.L10308:
.LBE21820:
.LBE21825:
.LBE21830:
.LBE21836:
.LBE21843:
.LBE21849:
.LBE21853:
.LBE21858:
.LBE22167:
.LBB22168:
.LBB21729:
.LBB21728:
.LBB21689:
.LBB21687:
	cmp	r3, #255
.LBB21684:
.LBB21679:
.LBB21674:
.LBB21671:
	movne	r5, #255
.LBE21671:
.LBE21674:
.LBE21679:
.LBE21684:
	bne	.L10138
.LVL10468:
.L10114:
.LBB21685:
.LBB21680:
.LBB21675:
.LBB21672:
	mov	r3, #-16777216
	b	.L10139
.LVL10469:
.L10307:
.LBE21672:
.LBE21675:
.LBE21680:
.LBE21685:
	cmp	r3, #0
	bne	.L10138
.LVL10470:
.L10112:
.LBB21686:
.LBB21681:
.LBB21676:
.LBB21673:
	mov	r3, #0
	b	.L10139
.LVL10471:
.L10335:
.LBE21673:
.LBE21676:
.LBE21681:
.LBE21686:
.LBE21687:
.LBE21689:
.LBE21728:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10472:
	b	.L10118
.LVL10473:
.L10079:
.LBE21729:
.LBE22168:
.LBB22169:
.LBB22164:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10080
.LVL10474:
.L10081:
.LBE22164:
.LBE22169:
.LBB22170:
.LBB21915:
.LBB21914:
	mov	r3, #0
	b	.L10082
.LVL10475:
.L9995:
.LBE21914:
.LBE21915:
.LBE22170:
.LBB22171:
.LBB21859:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	movne	r1, #1
	strne	r1, [sp, #76]
	bne	.L9997
	b	.L9993
.LVL10476:
.L10145:
.LBB21854:
	mov	r1, #1
	b	.L9996
.LVL10477:
.L10100:
.LBE21854:
.LBE21859:
.LBE22171:
.LBB22172:
	cmp	r3, #0
	beq	.L10120
.LVL10478:
	cmp	r3, #2
	bne	.L10122
.LVL10479:
.L10121:
	add	r3, r10, #15808
	add	r3, r3, #56
	subs	r3, r7, r3
	movne	r3, #1
.L10123:
.LVL10480:
.LBB22173:
.LBI22173:
.LBB22174:
	ldr	r2, [r7, #12]
.LBE22174:
.LBE22173:
	ldrb	r5, [fp, #3772]	@ zero_extendqisi2
.LBB22177:
.LBB22175:
	rsb	r3, r3, #0
.LVL10481:
	and	r3, r3, #6
.LVL10482:
	bic	r2, r2, #6
	orr	r3, r2, r3
.LBE22175:
.LBE22177:
	cmp	r5, #0
.LBB22178:
.LBB22176:
	str	r3, [r7, #12]
.LVL10483:
.LBE22176:
.LBE22178:
	beq	.L10124
	ldr	r2, [fp, #3768]
	ldr	r3, [fp, #424]
	cmp	r2, r3
	beq	.L10125
.LVL10484:
.LBB22179:
	ldr	r3, .L10359+64
	ldrb	r2, [r3, #-1103]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10355
.L10126:
.LBE22179:
	ldr	r0, [fp, #424]
	bl	C3D_BindProgram
.LVL10485:
.L10124:
	mov	r4, r5
.L10125:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	sub	r3, r3, #12
	cmp	r3, #1
	bls	.L10127
.L10129:
	mov	r6, #1
.L10128:
.LVL10486:
.LBB22180:
	mov	r5, #0
.LBB22181:
	add	r7, r10, #20992
	add	r7, r7, #124
.LVL10487:
.L10135:
.LBE22181:
	cmp	r6, #1
	beq	.L10130
.LBB22182:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10488:
	ldrb	r2, [r7, r5]	@ zero_extendqisi2
	mov	r1, #1
	cmp	r2, #0
	movne	r2, #1
	lslne	r2, r2, r5
	cmp	r5, #0
	ldrbeq	r3, [r8, #639]	@ zero_extendqisi2
	mov	r0, #0
	orreq	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10489:
.L10130:
.LBE22182:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3644]
	cmp	r3, #0
	beq	.L10133
.LVL10490:
.LBB22183:
.LBI22183:
.LBB22184:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10133
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10356
.LVL10491:
.L10133:
.LBE22184:
.LBE22183:
	mov	r0, r10
	ldr	r3, [sp, #64]
	ldr	r2, [fp, #3608]
	bl	drawWithTexture
.LVL10492:
.L10134:
	add	r5, r5, #1
.LVL10493:
	cmp	r6, r5
	bne	.L10135
.LBE22180:
	cmp	r6, #1
	beq	.L10136
	mov	r5, #0
.LVL10494:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10495:
.LBB22185:
.LBI22185:
.LBB22186:
	mov	r1, #1
	ldrb	r2, [r8, #638]	@ zero_extendqisi2
	ldrb	r3, [r8, #637]	@ zero_extendqisi2
	lsl	r2, r2, #2
	orr	r2, r2, r3, lsl r1
	ldrb	r3, [r8, #636]	@ zero_extendqisi2
	mov	r0, r5
	orr	r2, r2, r3
	ldrb	r3, [r8, #639]	@ zero_extendqisi2
	orr	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10496:
.L10136:
.LBE22186:
.LBE22185:
	cmp	r4, #0
	beq	.L10040
	ldr	r0, [fp, #3768]
	bl	C3D_BindProgram
.LVL10497:
	b	.L10040
.LVL10498:
.L10356:
.LBB22187:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10499:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawBothEyes
.LVL10500:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L10134
.LVL10501:
.L10127:
.LBE22187:
	ldrb	r3, [r8, #1624]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10129
	ldrb	r3, [r8, #1625]	@ zero_extendqisi2
	cmp	r3, #0
	moveq	r6, #3
	movne	r6, #1
	b	.L10128
.LVL10502:
.L10120:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10121
.LVL10503:
.L10122:
	mov	r3, #0
	b	.L10123
.LVL10504:
.L10355:
.LBB22188:
	mov	r2, #1
	ldr	r0, .L10359+68
	strb	r2, [r3, #-1103]
	bl	logWarn
.LVL10505:
	b	.L10126
.LVL10506:
.L10334:
.LBE22188:
.LBE22172:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawMultiBatch
.LVL10507:
	b	.L10040
.LVL10508:
.L10353:
.LBB22189:
.LBB22044:
.LBB21963:
.LBI21963:
.LBB21964:
.LBE21964:
.LBE21963:
	mov	r3, #1
	mov	r1, #0
	mov	r2, r3
	mov	r0, r1
	str	r3, [sp, #4]
.LBB21966:
.LBB21965:
	str	r5, [sp, #272]
.LVL10509:
.LBE21965:
.LBE21966:
	bl	C3D_AlphaBlend
.LVL10510:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10511:
	b	.L10093
.L10352:
.LBB21967:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBB21968:
.LBB21969:
	mov	r2, #8
.LBE21969:
.LBE21968:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
.LBB21972:
.LBB21973:
	mov	r4, #1
.LBE21973:
.LBE21972:
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB21976:
.LBB21977:
	ldr	r1, [r6, #12]
.LBE21977:
.LBE21976:
	lsrne	r3, r3, #5
.LVL10512:
.LBB21979:
.LBI21976:
.LBB21978:
	rsb	r3, r3, #0
.LVL10513:
	bic	r1, r1, #6
	and	r3, r3, #6
.LVL10514:
	orr	r3, r1, r3
	str	r3, [r6, #12]
.LVL10515:
.LBE21978:
.LBE21979:
.LBB21980:
.LBI21980:
.LBB21981:
.LBE21981:
.LBE21980:
.LBB21983:
.LBI21972:
.LBB21974:
.LBE21974:
.LBE21983:
	ldrb	r3, [r8, #2412]	@ zero_extendqisi2
	lsl	r3, r3, r2
	orr	r3, r3, #-16777216
.LBB21984:
.LBB21985:
	str	r3, [sp, #324]
.LBE21985:
.LBE21984:
.LBB21987:
.LBB21982:
	ldr	r3, .L10359+72
	str	r3, [sp, #272]
.LBE21982:
.LBE21987:
.LBB21988:
.LBB21975:
	add	r3, sp, #280
	strh	r4, [r3]	@ movhi
.LVL10516:
.LBE21975:
.LBE21988:
.LBB21989:
.LBI21989:
.LBB21990:
.LBE21990:
.LBE21989:
.LBB21993:
.LBB21970:
	add	r3, sp, #300
	strh	r2, [r3]	@ movhi
.LBE21970:
.LBE21993:
.LBB21994:
.LBB21995:
	add	r3, sp, #320
	strh	r2, [r3]	@ movhi
.LBE21995:
.LBE21994:
.LBB21997:
.LBB21991:
	ldr	r3, .L10359+76
.LBE21991:
.LBE21997:
.LBB21998:
.LBB21999:
	add	r2, sp, #292
.LBE21999:
.LBE21998:
.LBB22001:
.LBB21992:
	str	r3, [sp, #284]
.LVL10517:
.LBE21992:
.LBE22001:
.LBB22002:
.LBI21998:
.LBB22000:
	ldr	r3, .L10359+80
	strh	r3, [r2]	@ movhi
.LVL10518:
.LBE22000:
.LBE22002:
.LBB22003:
.LBI21968:
.LBB21971:
.LBE21971:
.LBE22003:
.LBB22004:
.LBI22004:
.LBB22005:
	ldr	r3, .L10359+84
.LBE22005:
.LBE22004:
.LBB22007:
.LBB22008:
	add	r2, sp, #312
.LVL10519:
.LBE22008:
.LBE22007:
.LBB22010:
.LBB22006:
	str	r3, [sp, #304]
.LVL10520:
.LBE22006:
.LBE22010:
.LBB22011:
.LBI22007:
.LBB22009:
	ldr	r3, .L10359+88
	strh	r3, [r2]	@ movhi
.LVL10521:
.LBE22009:
.LBE22011:
.LBB22012:
.LBI21994:
.LBB21996:
.LBE21996:
.LBE22012:
.LBB22013:
.LBI21984:
.LBB21986:
.LBE21986:
.LBE22013:
.LBB22014:
.LBI22014:
.LBB22015:
	ldr	r3, .L10359+4
	str	r3, [sp, #332]
.LVL10522:
.LBE22015:
.LBE22014:
.LBB22016:
.LBI22016:
.LBB22017:
	ldr	r3, .L10359+12
	str	r3, [sp, #340]
.LVL10523:
.LBE22017:
.LBE22016:
	ldr	r3, [sp, #100]
	ldr	r0, [r3, #536]
	bl	C3D_BindProgram
.LVL10524:
	add	r3, r8, #2400
.LBB22018:
.LBB22019:
	mov	lr, #1065353216
.LBE22019:
.LBE22018:
	vldr.32	s15, [r3, #8]
.LBB22030:
.LBB22024:
	vldr.32	s13, .L10359
.LBE22024:
.LBE22030:
	vldr.32	s14, [r3, #4]
.LVL10525:
	ldr	r3, [sp, #100]
.LBB22031:
.LBB22025:
	ldr	r2, .L10359+20
.LBE22025:
.LBE22031:
	add	ip, r3, #540
	ldrsb	r3, [ip]
.LVL10526:
.LBB22032:
.LBI22018:
.LBB22026:
.LBB22020:
.LBI22020:
.LBB22021:
	ldr	r1, .L10359+16
.LBE22021:
.LBE22020:
.LBE22026:
.LBE22032:
	ldrsb	ip, [ip, #1]
.LBB22033:
.LBB22027:
.LBB22023:
.LBB22022:
	strb	r4, [r1, r3]
.LVL10527:
.LBE22022:
.LBE22023:
.LBE22027:
.LBE22033:
	mov	r0, #0
.LBB22034:
.LBB22028:
	add	r3, r2, r3, lsl #4
.LVL10528:
.LBE22028:
.LBE22034:
.LBB22035:
.LBB22036:
.LBB22037:
.LBB22038:
	strb	r4, [r1, ip]
.LBE22038:
.LBE22037:
	add	ip, r2, ip, lsl #4
.LBE22036:
.LBE22035:
	mov	r1, r6
.LBB22042:
.LBB22029:
	vstr.32	s14, [r3, #4]
	vstr.32	s13, [r3]
	str	lr, [r3, #12]	@ float
	str	lr, [r3, #8]	@ float
.LVL10529:
.LBE22029:
.LBE22042:
.LBB22043:
.LBI22035:
.LBB22041:
.LBB22040:
.LBI22037:
.LBB22039:
.LBE22039:
.LBE22040:
	vstr.32	s15, [ip, #4]
	vstr.32	s13, [ip]
	str	lr, [ip, #12]	@ float
	str	lr, [ip, #8]	@ float
.LVL10530:
.LBE22041:
.LBE22043:
	bl	C3D_TexBind
.LVL10531:
	mov	r1, r6
	mov	r0, r4
	bl	C3D_TexBind
.LVL10532:
	mov	r1, r6
	mov	r0, #2
	bl	C3D_TexBind
.LVL10533:
	b	.L10093
.LVL10534:
.L10351:
.LBE21967:
.LBE22044:
.LBE22189:
.LBB22190:
.LBB21916:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10535:
	b	.L10076
.LVL10536:
.L10354:
.LBE21916:
.LBE22190:
.LBB22191:
.LBB22165:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10537:
	b	.L10086
.LVL10538:
.L10144:
.LBE22165:
.LBE22191:
.LBB22192:
.LBB21860:
	mov	r1, #0
	b	.L9996
.LVL10539:
.L10024:
.LBB21855:
.LBB21850:
.LBB21844:
.LBB21837:
	ldr	r3, .L10359+92
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
	b	.L10022
.L10360:
	.align	2
.L10359:
	.word	0
	.word	983055
	.word	196612
	.word	65537
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	917571
	.word	__C3D_Context
	.word	131074
	.word	196835
	.word	65541
	.word	16711935
	.word	131076
	.word	983042
	.word	196611
	.word	6226015
	.word	.LANCHOR13
	.word	.LC314
	.word	196836
	.word	-16776961
	.word	4069
	.word	-65536
	.word	4067
	.word	.LC309
.LBE21837:
.LBE21844:
.LBE21850:
.LBE21855:
.LBE21860:
.LBE22192:
.LFE442:
	.size	flushBatch, .-flushBatch
@@ dc helper
flushBatch:
.LVL10501:
.LFB442:
	@ args = 0, pretend = 0, frame = 368
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11}
	add	fp, r0, #12288
	ldr	r3, [fp, #3608]
	sub	sp, sp, #436
	str	r3, [sp, #104]
	ldrb	r3, [fp, #3832]	@ zero_extendqisi2
	mov	r10, r0
	cmp	r3, #0
	ldr	r5, [fp, #3604]
	ldr	r7, [fp, #3644]
	bne	.L10994
.LVL10502:
.L10632:
	ldr	r3, [sp, #104]
	subs	r3, r5, r3
.LVL10503:
	str	r3, [sp, #64]
	beq	.L10662
	cmp	r7, #0
	beq	.L10662
	add	r2, r10, #28672
	ldrb	r3, [r2, #936]	@ zero_extendqisi2
.LVL10504:
	str	r2, [sp, #100]
	cmp	r3, #0
	beq	.L10665
	add	r8, r10, #20480
	ldr	r2, [r2, #932]
	ldr	r3, [r8, #348]
	cmp	r2, r3
	beq	.L10995
.L10665:
	ldr	r3, .L11029+12
	ldr	r3, [r3]
	cmp	r3, #0
	beq	.L10701
	ldr	r4, .L11029+16
	ldr	r5, .L11029+20
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	add	r9, r10, #16384
	bls	.L10702
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10703
.L10701:
.LBB21408:
	ldr	r3, .L11029+24
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10996
.L10704:
.LBE21408:
.LBB21409:
.LBB21410:
	mov	r2, #0
	mov	r3, #1
.LBE21410:
.LBE21409:
	ldr	r1, [fp, #3604]
.LBB21413:
.LBB21411:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
.LBE21411:
.LBE21413:
	str	r1, [fp, #3608]
.LVL10505:
.LBB21414:
.LBI21409:
.LBB21412:
	ldr	r1, [fp, #3644]
	cmp	r0, r2
	str	r1, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
.LBE21412:
.LBE21414:
.LBB21415:
.LBB21416:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
.LVL10506:
.L10631:
.LBE21416:
.LBE21415:
	add	sp, sp, #436
	@ sp needed
	vldm	sp!, {d8-d11}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL10507:
.L10703:
.LBB21420:
.LBI21420:
.LBB21421:
.LBB21422:
.LBI21422:
.LBB21423:
	add	r3, r10, #20480
	ldr	r1, [r3, #356]
	ldr	r2, [r3, #348]
	cmp	r1, r2
.LVL10508:
	ldreq	r6, [r3, #352]
	movne	r6, #17
	addeq	r6, r6, #17
	bl	CtrGpu_queueCapacity
.LVL10509:
.LBE21423:
.LBE21422:
	cmp	r0, r6
	bcs	.L10997
.L10707:
.LBB21424:
	ldr	r3, .L11029+28
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10998
.L10711:
.LBE21424:
.LVL10510:
.LBB21425:
.LBI21425:
.LBB21426:
	mov	r0, r10
	add	r1, sp, #272
	bl	endFrameEarly
.LVL10511:
	mov	r0, r10
	add	r1, sp, #272
	bl	resumeFrame
.LVL10512:
.L10702:
.LBE21426:
.LBE21425:
.LBE21421:
.LBE21420:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	CtrDrawpath_batch
.LVL10513:
	cmp	r0, #0
	bne	.L10712
	ldr	r3, [sp, #100]
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10999
	add	r8, r10, #20480
	ldrb	r3, [r8, #2320]	@ zero_extendqisi2
	sub	r2, r3, #1
	cmp	r3, #4
	cmpne	r2, #1
	bls	.L11000
	mov	r0, r10
	bl	prophecyBatches
.LVL10514:
	cmp	r0, #0
	bne	.L11001
	ldrb	r3, [r8, #1639]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L11002
	ldrb	r3, [r8, #2160]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L11003
	ldrb	r4, [r8, #2280]	@ zero_extendqisi2
	cmp	r4, #0
	bne	.L11004
	ldrb	r5, [r8, #2401]	@ zero_extendqisi2
	cmp	r5, #0
	bne	.L11005
	ldr	r3, [fp, #3660]
	cmp	r3, #1
	bhi	.L11006
	ldr	r3, [sp, #100]
.LBB21436:
.LBB21437:
	ldr	r7, [fp, #3644]
.LBE21437:
.LBE21436:
	ldr	r3, [r3, #564]
	str	r3, [sp, #72]
	cmp	r3, #0
.LBB21711:
.LBB21712:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBE21712:
.LBE21711:
	beq	.L10772
.LVL10515:
.LBB21888:
.LBI21888:
.LBB21889:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB21890:
.LBB21891:
	ldr	r2, [r7, #12]
.LBE21891:
.LBE21890:
	lsrne	r3, r3, #5
.LVL10516:
.LBB21894:
.LBI21890:
.LBB21892:
	rsb	r3, r3, #0
.LVL10517:
	and	r3, r3, #6
.LVL10518:
	bic	r2, r2, #6
	orr	r2, r2, r3
.LBE21892:
.LBE21894:
.LBB21895:
.LBB21896:
	ldr	r1, [sp, #72]
.LBE21896:
.LBE21895:
.LBB21898:
.LBB21893:
	str	r2, [r7, #12]
.LVL10519:
.LBE21893:
.LBE21898:
.LBB21899:
.LBI21895:
.LBB21897:
	ldr	r2, [r1, #12]
	add	r4, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	add	r6, r10, #16000
	str	r5, [sp, #80]
	add	r5, r10, #16064
	str	r4, [sp, #68]
	str	r4, [sp, #76]
	str	r3, [r1, #12]
.LVL10520:
.LBE21897:
.LBE21899:
.LBB21900:
	add	r6, r6, #60
	add	r5, r5, #12
.LVL10521:
.L10775:
	mov	ip, r4
	ldr	lr, [r6, #4]!
	add	r4, r4, #20
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
	cmp	r6, r5
	str	r3, [ip]
	bne	.L10775
.LBE21900:
.LBB21901:
.LBB21902:
	mov	r3, #0
	str	r3, [sp, #288]
	mov	r3, #512
.LBE21902:
.LBE21901:
	add	r4, r10, #24576
.LBB21906:
.LBB21903:
	str	r3, [sp, #276]
.LBE21903:
.LBE21906:
	ldrb	r3, [r4, #1464]	@ zero_extendqisi2
.LBB21907:
.LBB21908:
	mov	r2, #4
.LBE21908:
.LBE21907:
	cmp	r3, #2
.LBB21911:
.LBB21912:
	ldr	r3, .L11029+32
	add	r1, sp, #272
	strh	r3, [r1]	@ movhi
.LBE21912:
.LBE21911:
.LBB21914:
.LBB21915:
	movne	r3, #3
.LBE21915:
.LBE21914:
.LBB21916:
.LBB21917:
	addeq	r1, sp, #280
	addeq	r1, r1, #2
.LBE21917:
.LBE21916:
.LBB21920:
.LBB21909:
	str	r2, [sp, #280]
.LBE21909:
.LBE21920:
.LBB21921:
.LBB21918:
	strheq	r2, [r1]	@ movhi
	add	r2, sp, #272
	strh	r3, [r2, #2]	@ movhi
.LBE21918:
.LBE21921:
.LBB21922:
.LBB21923:
	ldrb	r3, [r4, #1477]	@ zero_extendqisi2
	add	r2, r2, #2
	cmp	r3, #0
.LBE21923:
.LBE21922:
.LBB21948:
.LBB21904:
	ldr	r5, [sp, #80]
.LBE21904:
.LBE21948:
.LVL10522:
.LBB21949:
.LBI21901:
.LBB21905:
.LBE21905:
.LBE21949:
.LBB21950:
.LBI21911:
.LBB21913:
.LBE21913:
.LBE21950:
.LBB21951:
.LBI21907:
.LBB21910:
.LBE21910:
.LBE21951:
.LBB21952:
.LBI21952:
.LBB21953:
.LBE21953:
.LBE21952:
.LBB21954:
.LBI21916:
.LBB21919:
.LBE21919:
.LBE21954:
.LBB21955:
.LBI21922:
.LBB21946:
	beq	.L10777
	mov	r0, r10
	bl	palWeightNow
.LVL10523:
	mov	r3, #0
	ldr	r1, [r4, #1468]
	add	r2, r4, #1472
	cmp	r1, #255
	vstr.32	s0, [r2, #8]
	vmov.f32	s15, s0
	strb	r3, [r4, #1477]
	bhi	.L10777
.LBB21924:
.LVL10524:
.LBB21925:
.LBI21925:
.LBB21926:
	vcmp.f32	s0, #0
.LBE21926:
.LBE21925:
	mov	r3, #12
.LBB21940:
.LBB21935:
	vmrs	APSR_nzcv, FPSCR
.LBE21935:
.LBE21940:
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldrb	r3, [r3, #204]	@ zero_extendqisi2
.LBB21941:
.LBB21936:
	bls	.L10979
.LVL10525:
.LBB21927:
.LBI21927:
.LBB21928:
	vldr.32	s14, .L11029
	vcmp.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10980
	vldr.32	s13, .L11029+4
	vldr.32	s14, .L11029+8
	vmla.f32	s14, s0, s13
	vcvt.u32.f32	s14, s14
	vstr.32	s14, [sp, #80]	@ int
	ldrb	r5, [sp, #80]	@ zero_extendqisi2
.LVL10526:
.LBE21928:
.LBE21927:
.LBE21936:
.LBE21941:
	cmp	r5, r3
	beq	.L10782
.LVL10527:
.L10810:
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldr	r0, [r3, #208]
	ldr	r2, [r8, #348]
	add	r0, r0, #30
	cmp	r0, r2
	addhi	r0, r2, #60
	strhi	r0, [r3, #212]
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	str	r2, [r3, #208]
	strb	r5, [r3, #204]
.L10777:
.LBE21924:
	add	r4, r4, #1472
	vldr.32	s15, [r4, #8]
.LVL10528:
.LBE21946:
.LBE21955:
.LBB21956:
.LBI21956:
.LBB21957:
	vcmp.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	bls	.L10784
.LVL10529:
.LBB21958:
.LBI21958:
.LBB21959:
	vldr.32	s14, .L11029
	vcmp.f32	s15, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10786
.LVL10530:
.L10782:
	vldr.32	s13, .L11029+4
	vldr.32	s14, .L11029+8
	vmla.f32	s14, s15, s13
.LBE21959:
.LBE21958:
.LBE21957:
.LBE21956:
	vcvt.u32.f32	s15, s14
.LVL10531:
	vmov	r3, s15	@ int
	lsl	r3, r3, #24
.LVL10532:
.L10811:
.LBB21960:
.LBI21960:
.LBB21961:
.LBE21961:
.LBE21960:
	ldr	r8, [sp, #68]
	add	r6, sp, #292
.LBB21963:
.LBB21962:
	str	r3, [sp, #284]
.LVL10533:
.LBE21962:
.LBE21963:
	ldmia	r8!, {r0, r1, r2, r3}
	stmia	r6!, {r0, r1, r2, r3}
	ldr	r3, [r8]
	add	r4, sp, #312
	str	r3, [r6]
.LVL10534:
.LBB21964:
.LBI21964:
.LBB21965:
	ldr	r3, .L11029+120
.LBE21965:
.LBE21964:
	add	r5, sp, #172
.LBB21967:
.LBB21966:
	str	r3, [sp, #292]
.LVL10535:
.LBE21966:
.LBE21967:
	ldmia	r5!, {r0, r1, r2, r3}
	stmia	r4!, {r0, r1, r2, r3}
	ldr	r3, [r5]
	add	ip, sp, #332
	add	lr, sp, #192
	str	r3, [r4]
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
.LBB21968:
.LBB21969:
.LBB21970:
.LBB21971:
	mov	r4, #1
.LBE21971:
.LBE21970:
.LBE21969:
.LBE21968:
	str	r3, [ip]
	ldr	r5, [sp, #100]
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL10536:
	mov	r3, r5
	ldr	lr, [r3, #580]	@ float
.LVL10537:
	add	r3, r3, #540
	ldrsb	r3, [r3]
.LVL10538:
.LBB21979:
.LBB21976:
	ldr	r2, .L11029+140
.LBB21974:
.LBB21972:
	ldr	ip, .L11029+136
.LBE21972:
.LBE21974:
.LBE21976:
.LBE21979:
	mov	r1, r7
	ldr	r6, [r5, #572]	@ float
	ldr	r7, [r5, #568]	@ float
.LVL10539:
	ldr	r5, [r5, #576]	@ float
.LVL10540:
.LBB21980:
.LBI21968:
.LBB21977:
.LBB21975:
.LBI21970:
.LBB21973:
	strb	r4, [ip, r3]
.LVL10541:
.LBE21973:
.LBE21975:
.LBE21977:
.LBE21980:
	mov	r0, #0
.LBB21981:
.LBB21978:
	add	r3, r2, r3, lsl #4
.LVL10542:
	str	r5, [r3, #4]	@ float
	str	r7, [r3, #12]	@ float
	str	r6, [r3, #8]	@ float
	str	lr, [r3]	@ float
.LVL10543:
.LBE21978:
.LBE21981:
	bl	C3D_TexBind
.LVL10544:
	mov	r0, r4
	ldr	r1, [sp, #72]
	bl	C3D_TexBind
.LVL10545:
.LBB21982:
	mov	r4, #0
	add	r5, sp, #272
.LVL10546:
.L10788:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10547:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10548:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL10549:
	bne	.L10788
.LBE21982:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10789
.LVL10550:
.LBB21983:
.LBI21983:
.LBB21984:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10789
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L11007
.LVL10551:
.L10789:
.LBE21984:
.LBE21983:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10552:
.L10790:
.LBB21985:
	mov	r4, #0
.LVL10553:
	ldr	r5, [sp, #76]
.LVL10554:
.L10791:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10555:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10556:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL10557:
	bne	.L10791
.LVL10558:
.L10992:
.LBE21985:
	mov	r4, #0
	ldr	r3, .L11029+72
	ldr	r0, [fp, #3768]
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
	bl	C3D_BindProgram
.LVL10559:
	strb	r4, [r9, #3209]
.L10712:
.LBE21889:
.LBE21888:
	mov	r2, #1
	ldr	r3, [r9, #3512]
	strb	r2, [r9, #3540]
	cmp	r3, #0
	ldrge	r1, [r9, #3420]
	addge	r3, r3, r3, lsl #5
	addge	r3, r1, r3, lsl #3
	strb	r2, [r9, #3552]
	strbge	r2, [r3, #41]
.LBB21988:
.LBB21989:
	mov	r2, #1
	mov	r1, #0
.LBE21989:
.LBE21988:
	ldr	r3, [fp, #3604]
	ldr	r0, [sp, #100]
	str	r3, [fp, #3608]
	ldr	r3, [r0, #784]
	add	r3, r3, r2
	str	r3, [r0, #784]
.LVL10560:
.LBB21991:
.LBI21988:
.LBB21990:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
	ldr	r3, [fp, #3644]
	cmp	r0, r1
	str	r3, [fp, #3648]
	str	r2, [fp, #3660]
	strb	r2, [fp, #3664]
	strb	r1, [fp, #3772]
.LBE21990:
.LBE21991:
.LBB21992:
.LBB21417:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L10631
.LVL10561:
.L10662:
.LBE21417:
.LBE21992:
.LBB21993:
.LBB21418:
	mov	r2, #0
	mov	r3, #1
.LVL10562:
	ldrb	r1, [fp, #3630]	@ zero_extendqisi2
.LBE21418:
.LBE21993:
	str	r5, [fp, #3608]
.LVL10563:
.LBB21994:
.LBI21415:
.LBB21419:
	cmp	r1, r2
	str	r7, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L10631
.LVL10564:
.L10994:
.LBE21419:
.LBE21994:
.LBB21995:
.LBI21995:
.LBB21996:
	mov	ip, #0
	add	r2, fp, #3616
	strb	ip, [fp, #3832]
.LVL10565:
	ldrh	r2, [r2, #13]	@ unaligned
	add	r1, r0, #15936
	str	r2, [sp, #128]
	mov	r2, r1
	add	lr, r0, #28672
	ldr	r0, [fp, #3660]
.LVL10566:
	ldr	r2, [r2, #8]	@ unaligned
	str	r0, [sp, #108]
.LVL10567:
	ldrb	r0, [fp, #3664]	@ zero_extendqisi2
	str	r1, [sp, #116]
	str	r0, [sp, #120]
	ldrb	r0, [fp, #3772]	@ zero_extendqisi2
	add	r3, sp, #272
	str	r0, [sp, #124]
	ldr	r0, [r1]	@ unaligned
	ldr	r1, [r1, #4]	@ unaligned
	ldr	r4, [fp, #3836]
	ldr	r6, [fp, #3840]
	str	r3, [sp, #132]
	stmia	r3!, {r0, r1, r2}
.LVL10568:
	ldr	r3, [lr, #564]
	cmp	r4, #1
	str	lr, [sp, #100]
	str	r6, [sp, #96]
	str	r3, [sp, #112]
.LVL10569:
	bls	.L10633
.LBB21997:
.LVL10570:
	cmp	r6, ip
	beq	.L10635
	add	r8, r10, #16192
	add	r8, r8, #8
.LVL10571:
	str	r7, [sp, #80]
.LBB21998:
.LBB21999:
	mov	r6, ip
	mov	r7, r8
	mov	r9, r5
	add	r3, r10, #19200
.LVL10572:
	str	r3, [sp, #88]
	ldrb	r2, [r8, #16]	@ zero_extendqisi2
.LBB22000:
.LBB22001:
	add	r3, r10, #16384
.LBE22001:
.LBE22000:
.LBE21999:
.LBE21998:
	str	ip, [sp, #84]
.LBB22024:
.LBB22021:
.LBB22016:
.LBB22011:
	str	r3, [sp, #92]
	str	r4, [sp, #76]
.LVL10573:
.L10636:
.LBE22011:
.LBE22016:
	cmp	r2, r6
	bls	.L11008
.L10653:
	ldr	r0, [r8, #4]!
.LVL10574:
.LBB22017:
.LBI22000:
.LBB22012:
	ldrb	r1, [r0, #4]	@ zero_extendqisi2
	and	r1, r1, #15
.LVL10575:
	add	r3, r1, #15
	and	r3, r3, #15
	cmp	r3, #2
	bls	.L10990
	cmp	r1, #12
	beq	.L10990
	ands	r3, r1, #11
	bne	.L10986
	ldr	r5, [r0]
	cmp	r5, #0
	beq	.L10986
.LBE22012:
.LBE22017:
	ldr	ip, [fp, #3852]
.LBB22018:
.LBB22013:
	ldr	lr, [ip, #20]
	ldr	r2, [ip, #24]
	mul	lr, r2, lr
.LVL10576:
.LBB22002:
	cmp	lr, #0
	ble	.L10986
	ldr	r2, [ip, #28]
	b	.L10642
.L11030:
	.align	2
.L11029:
	.word	1065353216
	.word	1132396544
	.word	1056964608
	.word	gpuCmdBuf
	.word	gpuCmdBufOffset
	.word	gpuCmdBufSize
	.word	logged_.5
	.word	logged_.9
	.word	3651
	.word	-1030792151
	.word	logged_.8
	.word	.LC304
	.word	.LC312
	.word	.LC308
	.word	logged_.7
	.word	.LC303
	.word	921140
	.word	3892
	.word	__C3D_Context
	.word	921155
	.word	983295
	.word	-8355712
	.word	.LC299
	.word	.LC306
	.word	.LC311
	.word	.LC297
	.word	.LC298
	.word	.LC305
	.word	.LC310
	.word	.LC313
	.word	983055
	.word	196611
	.word	6227188
	.word	65540
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	-831624408
	.word	1315859240
	.word	.LC77
	.word	.LC300
	.word	.LC301
	.word	.LC302
	.word	.LC307
	.word	65537
	.word	5505108
	.word	15663343
.LVL10577:
.L11009:
	add	r3, r3, #1
.LVL10578:
	cmp	lr, r3
	add	r2, r2, #60
	beq	.L10986
.LVL10579:
.L10642:
	cmp	r0, r2
	bne	.L11009
.LBE22002:
.LVL10580:
	ldr	r2, [r10, #736]
.LBB22003:
	mov	r4, #0
.LBE22003:
	sub	r2, ip, r2
	ldr	ip, .L11029+36
	asr	r2, r2, #2
	mul	r2, ip, r2
.LVL10581:
.LBB22006:
	ldrh	ip, [r0, #8]
	ldrh	lr, [r0, #10]
.LVL10582:
	str	ip, [sp, #64]
	ldr	ip, [sp, #88]
	str	r0, [sp, #68]
	add	ip, ip, #68
	str	r5, [sp, #72]
	b	.L10645
.LVL10583:
.L10643:
	add	r4, r4, #1
.LVL10584:
	cmp	r4, #16
	add	ip, ip, #20
	beq	.L11010
.LVL10585:
.L10645:
.LBB22004:
.LBE22004:
.LBB22005:
	ldr	r0, [ip]
	cmp	r2, r0
	bne	.L10643
	ldr	r0, [ip, #4]
	cmp	r0, r3
	bne	.L10643
	ldr	r0, [ip, #8]
	cmp	r0, r1
	bne	.L10643
	ldrh	r0, [ip, #12]
	cmp	r0, lr
	bne	.L10643
	ldrh	r0, [ip, #14]
	ldr	r5, [sp, #64]
	cmp	r0, r5
	bne	.L10643
.LVL10586:
	add	r3, r4, r4, lsl #2
.LVL10587:
	add	r3, r10, r3, lsl #2
	add	r3, r3, #19200
	ldrb	ip, [r3, #84]	@ zero_extendqisi2
	b	.L10644
.LVL10588:
.L10986:
.LBE22005:
.LBE22006:
.LBE22013:
.LBE22018:
.LBE22021:
.LBE22024:
.LBE21997:
.LBB22027:
	ldr	r3, .L11029+40
	mov	r5, r9
	ldrb	r2, [r3]	@ zero_extendqisi2
	ldr	r4, [sp, #76]
	cmp	r2, #0
	ldr	r7, [sp, #80]
.LBE22027:
.LBB22028:
	bne	.L10635
	mov	r2, #1
	mov	r1, r4
	ldr	r0, .L11029+44
	strb	r2, [r3]
	bl	logWarn
.LVL10589:
.LBE22028:
	ldr	r3, [fp, #3840]
.LBB22029:
	ldr	r4, [fp, #3836]
.LBE22029:
	str	r3, [sp, #96]
.L10633:
.LBB22030:
.LVL10590:
	cmp	r4, #0
	beq	.L10660
.LVL10591:
.L10635:
	mov	r4, #0
	ldr	r2, [sp, #96]
.L10661:
.LVL10592:
	mov	r1, #0
	mov	r0, r10
	bl	addHoldDraw
.LVL10593:
	ldr	r3, [fp, #3836]
	add	r4, r4, #1
.LVL10594:
	cmp	r4, r3
.LBE22030:
	ldr	r2, [fp, #3840]
.LBB22031:
	bcc	.L10661
	str	r2, [sp, #96]
.LVL10595:
.L10660:
.LBE22031:
	mov	r0, r10
	ldr	r1, [sp, #96]
	ldr	r2, [fp, #3844]
	bl	addHoldDraw
.LVL10596:
	mov	r2, #0
	str	r2, [fp, #3836]
	str	r2, [fp, #3840]
	str	r2, [fp, #3844]
	ldr	r2, [sp, #104]
	ldr	r1, [sp, #112]
	str	r2, [fp, #3608]
	ldr	r2, [sp, #100]
	ldr	r3, [sp, #132]
	str	r5, [fp, #3604]
	str	r7, [fp, #3644]
	str	r1, [r2, #564]
	ldmia	r3!, {r0, r1, r2}
	ldr	r3, [sp, #116]
	add	ip, fp, #3616
	str	r0, [r3]	@ unaligned
	str	r1, [r3, #4]	@ unaligned
	str	r2, [r3, #8]	@ unaligned
	ldr	r3, [sp, #108]
	str	r3, [fp, #3660]
	ldr	r3, [sp, #120]
	strb	r3, [fp, #3664]
	ldr	r3, [sp, #124]
	strb	r3, [fp, #3772]
	ldr	r3, [sp, #128]
	strh	r3, [ip, #13]	@ unaligned
.LVL10597:
	b	.L10632
.LVL10598:
.L10996:
.LBE21996:
.LBE21995:
.LBB22050:
	mov	r2, #1
	ldr	r0, .L11029+48
	strb	r2, [r3]
	bl	logWarn
.LVL10599:
	b	.L10704
.L10995:
.LBE22050:
.LBB22051:
.LBB22052:
	vldr.32	s13, .L11029+144
	vldr.32	s12, .L11029+148
	vmov.f32	s11, s13
	vmov.f32	s10, s12
	ldr	r3, [sp, #104]
	ldr	r2, [fp, #3600]
	add	r3, r3, r3, lsl #1
	add	r1, r5, r5, lsl #1
	add	r3, r2, r3, lsl #3
	add	r2, r2, r1, lsl #3
.L10666:
.LVL10600:
.LBB22053:
.LBB22054:
	vldr.32	s14, [r3]
.LVL10601:
	vcmpe.f32	s14, s10
	vldr.32	s15, [r3, #4]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s14
	vmovle.f32	s10, s14
.LVL10602:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s12
	vmovle.f32	s11, s14
.LVL10603:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s15
	vmovle.f32	s12, s15
.LVL10604:
	vmrs	APSR_nzcv, FPSCR
.LBE22054:
	add	r3, r3, #24
.LVL10605:
	vmovle.f32	s13, s15
.LVL10606:
	cmp	r2, r3
	bne	.L10666
.LVL10607:
.LBE22053:
.LBB22055:
	ldr	r3, [fp, #3660]
.LVL10608:
	cmp	r3, #0
	beq	.L10667
.LVL10609:
	ldr	r2, [fp, #3648]
	cmp	r3, #1
	str	r2, [sp, #136]
.LVL10610:
	beq	.L10816
.LVL10611:
	ldr	r2, [fp, #3652]
	cmp	r3, #2
	str	r2, [sp, #140]
.LVL10612:
	beq	.L10817
.LVL10613:
	ldr	r3, [fp, #3656]
	mov	r1, #2
	str	r3, [sp, #144]
.LVL10614:
	mov	r3, #3
.LVL10615:
.L10668:
.LBE22055:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	streq	r3, [sp, #76]
	beq	.L10671
	add	r1, r1, #2
	str	r1, [sp, #76]
.L10669:
.LVL10616:
	add	r3, sp, r3, lsl #2
.LVL10617:
	str	r2, [r3, #136]
.LBB22056:
.LVL10618:
.L10671:
.LBB22057:
	vcvt.f64.f32	d7, s10
	vmov.f64	d10, d7
	vcvt.f64.f32	d7, s11
	vmov.f64	d9, d7
	vcvt.f64.f32	d7, s12
	vmov.f64	d11, d7
	vcvt.f64.f32	d7, s13
.LBE22057:
	mov	r7, #0
.LBB22103:
	vmov.f64	d8, d7
.LBB22058:
.LBB22059:
	add	r3, r10, #15808
	add	r3, r3, #56
	str	r3, [sp, #80]
	add	r3, sp, #136
	str	r3, [sp, #72]
	add	r3, sp, #152
	add	r6, sp, #272
	add	r9, r10, #16384
	str	r3, [sp, #68]
	str	fp, [sp, #88]
.LVL10619:
.L10700:
.LBE22059:
.LBE22058:
	ldr	r3, [sp, #72]
	ldr	r4, [r3], #4
	str	r3, [sp, #72]
.LVL10620:
.LBB22096:
.LBI22058:
.LBB22089:
	ldr	r3, [sp, #80]
	cmp	r4, r3
	beq	.L10672
.LVL10621:
.LBB22060:
	ldr	ip, [r10, #740]
	cmp	ip, #0
	movne	r2, #0
	ldrne	r3, [r10, #736]
	beq	.L10674
.LVL10622:
.L10684:
.LBB22061:
	ldrb	r1, [r3]	@ zero_extendqisi2
	cmp	r1, #0
	beq	.L10676
	ldr	r5, [r3, #28]
	cmp	r5, #0
	beq	.L10676
.LVL10623:
.LBB22062:
	ldr	lr, [r3, #20]
	ldr	r1, [r3, #24]
	mul	lr, r1, lr
	cmp	lr, #0
	movgt	r0, #0
	ble	.L10676
.LVL10624:
.L10680:
.LBB22063:
.LBE22063:
.LBB22064:
	cmp	r4, r5
	ldr	r1, [r5, #52]
	beq	.L10678
	cmp	r4, r1
	beq	.L10820
.LBE22064:
	add	r0, r0, #1
.LVL10625:
	cmp	r0, lr
	add	r5, r5, #60
.LVL10626:
	bne	.L10680
.LVL10627:
.L10676:
.LBE22062:
.LBE22061:
	add	r2, r2, #1
.LVL10628:
	cmp	r2, ip
	add	r3, r3, #100
.LVL10629:
	bne	.L10684
.LVL10630:
.L10674:
.LBE22060:
.LBB22071:
	ldr	r3, [sp, #100]
	ldr	r3, [r3, #464]
	cmp	r3, #0
	beq	.L10685
	mov	r2, #0
	ldr	r1, [r3, #-16]
	sub	r3, r3, #4
.LBB22072:
.LBB22073:
.LVL10631:
.LBE22073:
.LBE22072:
	cmp	r1, r2
	ble	.L10685
.L10692:
.LBB22079:
	ldr	r5, [r3, #4]!
.LVL10632:
.LBB22074:
	add	ip, r5, #28
	cmp	r4, ip
	add	r0, r5, #52
	beq	.L10823
.LVL10633:
.LBE22074:
.LBE22079:
.LBB22080:
.LBB22075:
	cmp	r4, r0
	beq	.L11011
.LBE22075:
.LBE22080:
	add	r2, r2, #1
.LVL10634:
.LBB22081:
.LBB22076:
.LBE22076:
.LBE22081:
	cmp	r1, r2
	bgt	.L10692
.LVL10635:
.L10685:
.LBE22071:
.LBB22084:
	ldr	r1, [r9, #3424]
	cmp	r1, #0
	beq	.L10696
	ldr	r2, [r9, #3420]
	mov	r3, #0
	add	r2, r2, #12
	b	.L10695
.LVL10636:
.L10693:
	add	r3, r3, #1
.LVL10637:
	cmp	r3, r1
	add	r2, r2, #264
	beq	.L10696
.LVL10638:
.L10695:
	cmp	r4, r2
	bne	.L10693
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L11029+52
	bl	snprintf
.LVL10639:
.L10694:
.LBE22084:
.LBE22089:
.LBE22096:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10640:
	mov	r2, #40
	mov	r5, r0
.LVL10641:
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10642:
	bl	memset
.LVL10643:
	b	.L10675
.LVL10644:
.L10990:
.LBE22103:
.LBE22056:
.LBE22052:
.LBE22051:
.LBB22119:
.LBB22049:
.LBB22032:
.LBB22025:
.LBB22022:
	add	r6, r6, #1
.LVL10645:
	cmp	r2, r6
	bhi	.L10653
.L11008:
.LBE22022:
.LBE22025:
	ldr	r3, [sp, #84]
	ldr	r2, [sp, #96]
	add	r3, r3, #1
	cmp	r3, r2
	str	r3, [sp, #84]
.LVL10646:
	beq	.L10654
	add	r7, r7, #24
	mov	r8, r7
.LBB22026:
.LBB22023:
	mov	r6, #0
.LVL10647:
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	b	.L10636
.LVL10648:
.L11010:
.LBB22019:
.LBB22014:
	ldr	ip, [sp, #64]
	cmp	r1, #0
	mul	lr, ip, lr
	ldr	r0, [sp, #68]
	ldr	r5, [sp, #72]
.LVL10649:
	beq	.L10646
.LVL10650:
.LBB22007:
.LBB22008:
	cmp	lr, #0
	movne	r4, #0
.LVL10651:
	subne	r5, r5, #2
	strne	r8, [sp, #64]
	beq	.L10648
.LVL10652:
.L10652:
	ldrh	ip, [r5, #2]!
	add	r4, r4, #1
.LVL10653:
	add	ip, ip, #1
	tst	ip, #14
	moveq	ip, #1
	movne	ip, #0
.LVL10654:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L10652
.LVL10655:
.L10989:
	ldr	r8, [sp, #64]
.LVL10656:
.L10650:
.LBE22008:
.LBE22007:
	ldr	r5, [sp, #92]
	ldr	lr, [r5, #3204]
.LVL10657:
	add	r4, lr, #1
	and	lr, lr, #15
.LVL10658:
	add	lr, lr, lr, lsl #2
.LVL10659:
	add	lr, r10, lr, lsl #2
	str	r4, [r5, #3204]
.LVL10660:
	add	lr, lr, #19200
	ldrh	r4, [r0, #10]
.LVL10661:
	ldrh	r0, [r0, #8]
	strd	r2, [lr, #68]
.LVL10662:
	str	r1, [lr, #76]
	strh	r4, [lr, #80]	@ movhi
	strh	r0, [lr, #82]	@ movhi
	strb	ip, [lr, #84]
.LVL10663:
.L10644:
.LBE22014:
.LBE22019:
	cmp	ip, #0
	beq	.L10986
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	add	r6, r6, #1
.LVL10664:
	b	.L10636
.LVL10665:
.L10646:
.LBB22020:
.LBB22015:
.LBB22009:
.LBB22010:
	cmp	lr, #0
	movne	r4, r1
.LVL10666:
	subne	r5, r5, #4
	strne	r8, [sp, #64]
	beq	.L10648
.LVL10667:
.L10651:
	ldr	ip, [r5, #4]!
	add	r4, r4, #1
.LVL10668:
	add	ip, ip, #1
	tst	ip, #254
	moveq	ip, #1
	movne	ip, #0
.LVL10669:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L10651
	b	.L10989
.LVL10670:
.L10648:
.LBE22010:
.LBE22009:
	mov	ip, #1
	b	.L10650
.LVL10671:
.L10654:
.LBE22015:
.LBE22020:
.LBE22023:
.LBE22026:
.LBE22032:
.LBB22033:
	ldr	r2, .L11029+56
	mov	r5, r9
	ldrb	r3, [r2]	@ zero_extendqisi2
.LVL10672:
	ldr	r4, [sp, #76]
	cmp	r3, #0
	ldr	r7, [sp, #80]
.LBE22033:
.LVL10673:
.LBB22034:
	bne	.L10659
	b	.L11012
.LVL10674:
.L11013:
.LBE22034:
.LBB22035:
.LBB22036:
	bl	C3D_GetTexEnv
.LVL10675:
	mov	r3, #4
	mov	r2, #2
	mov	r6, r3
.LVL10676:
.L10657:
.LBB22037:
.LBI22037:
.LBB22038:
	strh	r2, [r0, #16]	@ movhi
.LVL10677:
.LBE22038:
.LBE22037:
	mov	r1, #0
	mov	r0, r10
	ldr	r2, [fp, #3840]
	strb	r3, [fp, #3833]
	bl	addHoldDraw
.LVL10678:
.LBE22036:
	subs	r4, r4, r6
.LVL10679:
	beq	.L10655
.LVL10680:
.L10659:
.LBB22043:
	cmp	r4, #3
	mov	r0, #0
	bhi	.L11013
.LVL10681:
	cmp	r4, #1
	beq	.L11014
	bl	C3D_GetTexEnv
.LVL10682:
	mov	r3, #2
	mov	r2, #1
	mov	r6, r3
	b	.L10657
.L11014:
.LVL10683:
	bl	C3D_GetTexEnv
.LVL10684:
.LBB22041:
.LBB22039:
	mov	r1, #0
.LBE22039:
.LBE22041:
	ldr	r2, [fp, #3840]
.LBB22042:
.LBB22040:
	strh	r1, [r0, #16]	@ movhi
.LVL10685:
.LBE22040:
.LBE22042:
	mov	r0, r10
	strb	r4, [fp, #3833]
	bl	addHoldDraw
.LVL10686:
.LBE22043:
.L10655:
.LBE22035:
	mov	r0, #0
	bl	C3D_GetTexEnv
.LVL10687:
.LBB22044:
.LBI22044:
.LBB22045:
	mov	r3, #0
	strh	r3, [r0, #16]	@ movhi
.LVL10688:
.LBE22045:
.LBE22044:
	mov	r3, #1
	strb	r3, [fp, #3833]
	ldr	r3, [fp, #3840]
	str	r3, [sp, #96]
	b	.L10660
.LVL10689:
.L11012:
.LBB22046:
	mov	r3, #1
	mov	r1, r4
	ldr	r0, .L11029+60
	strb	r3, [r2]
	bl	logWarn
.LVL10690:
.LBE22046:
.LBB22047:
	ldr	r4, [fp, #3836]
.LBE22047:
.LBB22048:
.LVL10691:
	cmp	r4, #0
	bne	.L10659
	b	.L10655
.LVL10692:
.L10999:
.LBE22048:
.LBE22049:
.LBE22119:
.LBB22120:
.LBI21436:
.LBB21708:
	add	r8, sp, #272
.LBB21438:
	mov	r4, r0
.LBE21438:
	mov	r5, r8
.LBB21451:
.LBB21439:
.LBB21440:
	mov	r6, r0
.LBE21440:
.LBE21439:
.LBE21451:
	ldr	r2, [fp, #3644]
	add	r7, sp, #152
.LBB21452:
.LBB21453:
	ldr	r3, [r2, #12]
.LBE21453:
.LBE21452:
	str	r2, [sp, #72]
.LVL10693:
.LBB21455:
.LBI21452:
.LBB21454:
	bic	r3, r3, #6
	str	r3, [r2, #12]
.LVL10694:
.LBE21454:
.LBE21455:
	ldr	r3, [sp, #100]
.LBB21456:
.LBB21446:
.LBB21441:
	str	r7, [sp, #76]
.LBE21441:
.LBE21446:
.LBE21456:
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	str	r3, [sp, #68]
.LVL10695:
.LBB21457:
.L10714:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10696:
	mov	lr, r7
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r5, r5, #20
	str	r3, [lr]
.LBB21447:
.LBI21439:
.LBB21442:
	ldr	r3, .L11029+120
.LBE21442:
.LBE21447:
	add	r4, r4, #1
.LVL10697:
.LBB21448:
.LBB21443:
	str	r3, [r5, #-20]
	mvn	r3, #0
.LBE21443:
.LBE21448:
	cmp	r4, #6
.LBB21449:
.LBB21444:
	stmdb	r5, {r3, r6}
.LBE21444:
.LBE21449:
	add	r7, r7, #20
.LBB21450:
.LBB21445:
	str	r6, [r5, #-16]
	str	r6, [r5, #-12]
.LBE21445:
.LBE21450:
.LVL10698:
	bne	.L10714
.LBE21457:
	ldr	r3, [sp, #68]
	ldr	r7, [sp, #76]
	cmp	r3, #2
	beq	.L11015
.LVL10699:
.LBB21458:
.LBI21458:
.LBB21459:
.LBI21459:
.LBB21460:
.LBE21460:
.LBE21459:
.LBB21464:
.LBI21464:
.LBB21465:
.LBE21465:
.LBE21464:
.LBB21467:
.LBI21467:
.LBB21468:
.LBE21468:
.LBE21467:
.LBB21471:
.LBI21471:
.LBB21472:
.LBE21472:
.LBE21471:
.LBE21458:
.LBB21483:
.LBI21483:
.LBB21484:
.LBI21484:
.LBB21485:
.LBE21485:
.LBE21484:
.LBB21489:
.LBI21489:
.LBB21490:
.LBE21490:
.LBE21489:
.LBB21492:
.LBI21492:
.LBB21493:
.LBE21493:
.LBE21492:
.LBB21495:
.LBI21495:
.LBB21496:
.LBE21496:
.LBE21495:
.LBE21483:
.LBB21506:
.LBI21506:
.LBB21507:
.LBI21507:
.LBB21508:
.LBE21508:
.LBE21507:
.LBB21511:
.LBI21511:
.LBB21512:
.LBE21512:
.LBE21511:
.LBB21514:
.LBI21514:
.LBB21515:
.LBE21515:
.LBE21514:
.LBB21517:
.LBI21517:
.LBB21518:
.LBE21518:
.LBE21517:
.LBE21506:
.LBB21525:
.LBI21525:
.LBB21526:
.LBI21526:
.LBB21527:
.LBE21527:
.LBE21526:
.LBB21530:
.LBI21530:
.LBB21531:
.LBE21531:
.LBE21530:
.LBB21533:
.LBI21533:
.LBB21534:
.LBE21534:
.LBE21533:
.LBB21536:
.LBI21536:
.LBB21537:
.LBE21537:
.LBE21536:
.LBE21525:
.LBB21544:
.LBI21544:
.LBB21545:
.LBE21545:
.LBE21544:
.LBB21549:
.LBB21499:
.LBB21486:
	mvn	r3, #0
.LBE21486:
.LBE21499:
.LBE21549:
.LBB21550:
.LBB21475:
.LBB21461:
	mov	r1, #16
.LBE21461:
.LBE21475:
.LBE21550:
.LBB21551:
.LBB21546:
	mov	r0, #223
.LBE21546:
.LBE21551:
.LBB21552:
.LBB21500:
.LBB21487:
	str	r3, [sp, #304]
.LBE21487:
.LBE21500:
.LBE21552:
.LBB21553:
.LBB21539:
.LBB21528:
	str	r3, [sp, #344]
.LBE21528:
.LBE21539:
.LBE21553:
.LBB21554:
.LBB21476:
.LBB21469:
	mov	r2, #4
.LBE21469:
.LBE21476:
.LBE21554:
.LBB21555:
.LBB21501:
.LBB21497:
	mov	r3, #2
.LBE21497:
.LBE21501:
.LBE21555:
.LBB21556:
.LBB21547:
	add	ip, sp, #352
.LVL10700:
.LBE21547:
.LBE21556:
.LBB21557:
.LBB21477:
.LBB21462:
	str	r6, [sp, #288]
.LBE21462:
.LBE21477:
.LBE21557:
.LBB21558:
.LBB21502:
.LBB21488:
	str	r6, [sp, #296]
.LBE21488:
.LBE21502:
.LBB21503:
.LBB21494:
	str	r4, [sp, #300]
.LBE21494:
.LBE21503:
.LBE21558:
.LBB21559:
.LBB21540:
.LBB21535:
	str	r4, [sp, #340]
.LBE21535:
.LBE21540:
.LBE21559:
.LBB21560:
.LBB21520:
.LBB21509:
	str	r6, [sp, #328]
.LBE21509:
.LBE21520:
.LBE21560:
.LBB21561:
.LBB21541:
.LBB21529:
	str	r6, [sp, #336]
.LBE21529:
.LBE21541:
.LBE21561:
.LBB21562:
.LBB21548:
	strh	r0, [ip]	@ movhi
.LVL10701:
.LBE21548:
.LBE21562:
.LBB21563:
.LBI21563:
.LBB21564:
.LBE21564:
.LBE21563:
.LBB21566:
.LBB21478:
.LBB21463:
	str	r1, [sp, #276]
.LBE21463:
.LBE21478:
.LBE21566:
.LBB21567:
.LBB21521:
.LBB21510:
	str	r1, [sp, #316]
.LBE21510:
.LBE21521:
.LBE21567:
.LBB21568:
.LBB21569:
	add	r1, sp, #380
.LBE21569:
.LBE21568:
.LBB21572:
.LBB21479:
.LBB21470:
	str	r2, [sp, #280]
.LBE21470:
.LBE21479:
.LBE21572:
.LBB21573:
.LBB21504:
.LBB21498:
	str	r3, [sp, #308]
.LBE21498:
.LBE21504:
.LBE21573:
.LBB21574:
.LBB21522:
.LBB21516:
	str	r2, [sp, #320]
.LBE21516:
.LBE21522:
.LBE21574:
.LBB21575:
.LBB21570:
	strh	r2, [r1]	@ movhi
.LBE21570:
.LBE21575:
.LBB21576:
.LBB21577:
	add	r2, sp, #368
.LBE21577:
.LBE21576:
.LBB21580:
.LBB21542:
.LBB21538:
	str	r3, [sp, #348]
.LBE21538:
.LBE21542:
.LBE21580:
.LBB21581:
.LBB21578:
	strh	r3, [r2]	@ movhi
.LBE21578:
.LBE21581:
.LBB21582:
.LBB21565:
	mov	r3, #1
	add	r2, sp, #360
	strh	r3, [r2]	@ movhi
.LVL10702:
.LBE21565:
.LBE21582:
.LBB21583:
.LBI21576:
.LBB21579:
.LBE21579:
.LBE21583:
.LBB21584:
.LBI21584:
.LBB21585:
.LBE21585:
.LBE21584:
.LBB21588:
.LBB21480:
.LBB21473:
	ldr	r3, .L11029+84
.LBE21473:
.LBE21480:
.LBE21588:
.LBB21589:
.LBB21586:
	add	r2, sp, #372
.LVL10703:
.LBE21586:
.LBE21589:
.LBB21590:
.LBB21481:
.LBB21474:
	str	r3, [sp, #284]
.LBE21474:
.LBE21481:
.LBE21590:
.LBB21591:
.LBB21523:
.LBB21519:
	str	r3, [sp, #324]
.LBE21519:
.LBE21523:
.LBE21591:
.LBB21592:
.LBB21505:
.LBB21491:
	ldr	r3, .L11029+80
	str	r3, [sp, #292]
.LBE21491:
.LBE21505:
.LBE21592:
.LBB21593:
.LBB21543:
.LBB21532:
	str	r3, [sp, #332]
.LBE21532:
.LBE21543:
.LBE21593:
.LBB21594:
.LBB21482:
.LBB21466:
	ldr	r3, .L11029+64
	str	r3, [sp, #272]
.LBE21466:
.LBE21482:
.LBE21594:
.LBB21595:
.LBB21524:
.LBB21513:
	add	r3, r3, #32
	str	r3, [sp, #312]
.LBE21513:
.LBE21524:
.LBE21595:
.LBB21596:
.LBB21587:
	ldr	r3, .L11029+68
	strh	r3, [r2]	@ movhi
.LVL10704:
.LBE21587:
.LBE21596:
.LBB21597:
.LBI21568:
.LBB21571:
.L10716:
.LBE21571:
.LBE21597:
	ldr	r5, [sp, #100]
.LBB21598:
.LBB21599:
.LBB21600:
.LBB21601:
	mov	r4, #1
.LBE21601:
.LBE21600:
.LBE21599:
.LBE21598:
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL10705:
	mov	r3, r5
	vldr.32	s13, [r5, #656]
	vldr.32	s14, [r5, #660]
	vldr.32	s15, [r5, #664]
	vldr.32	s11, [r5, #668]
.LVL10706:
	vldr.32	s12, [r5, #672]
	ldr	lr, [r3, #684]	@ float
	add	r3, r3, #540
	ldrsb	r2, [r3]
.LVL10707:
.LBB21613:
.LBI21598:
.LBB21608:
.LBB21605:
.LBI21600:
.LBB21602:
.LBE21602:
.LBE21605:
	ldr	r1, .L11029+140
.LBE21608:
.LBE21613:
	ldrsb	r3, [r3, #1]
.LBB21614:
.LBB21609:
.LBB21606:
.LBB21603:
	ldr	ip, .L11029+136
.LBE21603:
.LBE21606:
.LBE21609:
.LBE21614:
	ldr	r6, [r5, #676]	@ float
	ldr	r5, [r5, #680]	@ float
.LBB21615:
.LBB21610:
.LBB21607:
.LBB21604:
	strb	r4, [ip, r2]
.LVL10708:
.LBE21604:
.LBE21607:
.LBE21610:
.LBE21615:
	mov	r0, #0
.LBB21616:
.LBB21611:
	add	r2, r1, r2, lsl #4
.LVL10709:
.LBE21611:
.LBE21616:
.LBB21617:
.LBB21618:
.LBB21619:
.LBB21620:
	strb	r4, [ip, r3]
.LBE21620:
.LBE21619:
	add	r3, r1, r3, lsl #4
.LBE21618:
.LBE21617:
	ldr	r1, [sp, #72]
.LBB21624:
.LBB21612:
	vstr.32	s13, [r2, #12]
	vstr.32	s14, [r2, #8]
	vstr.32	s15, [r2, #4]
	vstr.32	s11, [r2]
.LVL10710:
.LBE21612:
.LBE21624:
.LBB21625:
.LBI21617:
.LBB21623:
.LBB21622:
.LBI21619:
.LBB21621:
.LBE21621:
.LBE21622:
	vstr.32	s12, [r3, #12]
	str	r6, [r3, #8]	@ float
	str	r5, [r3, #4]	@ float
	str	lr, [r3]	@ float
.LVL10711:
.LBE21623:
.LBE21625:
	bl	C3D_TexBind
.LVL10712:
	ldr	r3, [sp, #68]
	mov	r0, r4
	cmp	r3, #2
	beq	.L11016
	ldr	r4, [sp, #72]
	mov	r1, r4
	bl	C3D_TexBind
.LVL10713:
	mov	r1, r4
	mov	r0, #2
	bl	C3D_TexBind
.LVL10714:
.L10718:
.LBB21626:
	mov	r4, #0
.LVL10715:
.L10719:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10716:
	mov	lr, r8
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10717:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r8, r8, #20
	str	r3, [ip]
.LVL10718:
	bne	.L10719
.LBE21626:
	ldr	r3, [sp, #68]
	cmp	r3, #2
	beq	.L10720
	mov	r1, #2
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10719:
	mov	r0, r10
	ldr	r1, [fp, #3608]
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10720:
	add	r3, r10, #20480
	mov	r0, #3
	ldrb	r1, [r3, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10721:
.L10721:
.LBB21627:
	mov	r4, #0
.LVL10722:
.L10722:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10723:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10724:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10725:
	bne	.L10722
.LVL10726:
.L10991:
.LBE21627:
.LBE21708:
.LBE22120:
.LBB22121:
.LBB21883:
.LBB21713:
	mov	r4, #0
	ldr	r3, .L11029+72
.LBE21713:
	ldr	r0, [fp, #3768]
.LBB21714:
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10727:
	str	r4, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10728:
.LBE21714:
	bl	C3D_BindProgram
.LVL10729:
	strb	r4, [r9, #3209]
.LVL10730:
	b	.L10712
.L11001:
.LBE21883:
.LBE22121:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	mov	r0, r10
	cmp	r3, #26
	ldr	r1, [sp, #64]
	beq	.L11017
.LVL10731:
	cmp	r3, #27
	beq	.L11018
	bl	drawProphecyBatch
.LVL10732:
	b	.L10712
.LVL10733:
.L11015:
.LBB22122:
.LBB21709:
.LBB21628:
.LBI21628:
.LBB21629:
.LBI21629:
.LBB21630:
.LBE21630:
.LBE21629:
.LBB21633:
.LBI21633:
.LBB21634:
.LBE21634:
.LBE21633:
.LBB21637:
.LBI21637:
.LBB21638:
.LBE21638:
.LBE21637:
.LBB21640:
.LBI21640:
.LBB21641:
.LBE21641:
.LBE21640:
.LBE21628:
.LBB21651:
.LBI21651:
.LBB21652:
.LBI21652:
.LBB21653:
.LBE21653:
.LBE21652:
.LBB21656:
.LBI21656:
.LBB21657:
.LBE21657:
.LBE21656:
.LBB21660:
.LBI21660:
.LBB21661:
.LBE21661:
.LBE21660:
.LBB21663:
.LBI21663:
.LBB21664:
.LBE21664:
.LBE21663:
.LBB21667:
.LBB21654:
	mvn	r3, #0
	str	r3, [sp, #304]
.LBE21654:
.LBE21667:
.LBB21668:
.LBB21665:
	ldr	r3, [sp, #68]
.LBE21665:
.LBE21668:
.LBE21651:
.LBB21674:
.LBB21675:
	add	r2, sp, #328
.LBE21675:
.LBE21674:
.LBB21678:
.LBB21669:
.LBB21662:
	str	r4, [sp, #300]
.LBE21662:
.LBE21669:
.LBB21670:
.LBB21666:
	str	r3, [sp, #308]
.LVL10734:
.LBE21666:
.LBE21670:
.LBE21678:
.LBB21679:
.LBI21674:
.LBB21676:
.LBE21676:
.LBE21679:
.LBB21680:
.LBB21644:
.LBB21631:
	str	r6, [sp, #288]
.LBE21631:
.LBE21644:
.LBE21680:
.LBB21681:
.LBB21671:
.LBB21655:
	str	r6, [sp, #296]
.LBE21655:
.LBE21671:
.LBE21681:
.LBB21682:
.LBB21677:
	strh	r3, [r2]	@ movhi
.LVL10735:
.LBE21677:
.LBE21682:
.LBB21683:
.LBI21683:
.LBB21684:
.LBE21684:
.LBE21683:
.LBB21686:
.LBB21645:
.LBB21639:
	mov	r3, #4
	str	r3, [sp, #280]
.LBE21639:
.LBE21645:
.LBB21646:
.LBB21632:
	mov	r3, #16
	str	r3, [sp, #276]
.LBE21632:
.LBE21646:
.LBE21686:
.LBB21687:
.LBB21685:
	mov	r3, #3
	add	r2, sp, #332
.LVL10736:
	strh	r3, [r2]	@ movhi
.LVL10737:
.LBE21685:
.LBE21687:
.LBB21688:
.LBI21688:
.LBB21689:
.LBE21689:
.LBE21688:
.LBB21692:
.LBB21693:
	mov	r3, #1
	add	r2, sp, #348
.LVL10738:
	strh	r3, [r2, #2]	@ movhi
.LBE21693:
.LBE21692:
.LBB21696:
.LBB21690:
	ldr	r3, [sp, #336]
.LBE21690:
.LBE21696:
	ldr	r4, [sp, #100]
.LVL10739:
.LBB21697:
.LBB21691:
	bic	r3, r3, #16711680
	bic	r3, r3, #53248
	orr	r3, r3, #8192
	str	r3, [sp, #336]
.LVL10740:
.LBE21691:
.LBE21697:
.LBB21698:
.LBI21692:
.LBB21694:
.LBE21694:
.LBE21698:
.LBB21699:
.LBB21647:
.LBB21635:
	ldr	r3, .L11029+76
.LBE21635:
.LBE21647:
.LBE21699:
	ldr	ip, [sp, #72]
.LBB21700:
.LBB21648:
.LBB21636:
	str	r3, [sp, #272]
.LBE21636:
.LBE21648:
.LBE21700:
.LBB21701:
.LBB21672:
.LBB21658:
	ldr	r3, .L11029+80
.LBE21658:
.LBE21672:
.LBE21701:
	add	lr, r4, #632
.LBB21702:
.LBB21673:
.LBB21659:
	str	r3, [sp, #292]
.LBE21659:
.LBE21673:
.LBE21702:
.LBB21703:
.LBB21649:
.LBB21642:
	ldr	r3, .L11029+84
.LBE21642:
.LBE21649:
.LBE21703:
.LBB21704:
.LBB21695:
	add	r2, r2, #2
.LBE21695:
.LBE21704:
.LBB21705:
.LBB21650:
.LBB21643:
	str	r3, [sp, #284]
.LBE21643:
.LBE21650:
.LBE21705:
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
.LVL10741:
	ldm	ip, {r0, r1}
	stm	lr, {r0, r1}
.LVL10742:
.LBB21706:
.LBI21706:
.LBB21707:
	ldr	r3, [r4, #644]
	orr	r3, r3, #6
	str	r3, [r4, #644]
.LVL10743:
	b	.L10716
.LVL10744:
.L10820:
.LBE21707:
.LBE21706:
.LBE21709:
.LBE22122:
.LBB22123:
.LBB22114:
.LBB22109:
.LBB22104:
.LBB22097:
.LBB22090:
.LBB22085:
.LBB22069:
.LBB22067:
.LBB22065:
	ldr	r3, .L11029+100
.LVL10745:
.L10679:
	ldrb	ip, [r5, #41]	@ zero_extendqisi2
	ldr	lr, .L11029+152
	cmp	ip, #0
	ldr	r1, .L11029+88
	movne	r1, lr
	ldr	ip, [r5, #24]
	str	r0, [sp, #4]
	str	r2, [sp]
	str	r1, [sp, #8]
	mov	r0, r6
.LVL10746:
	mov	r1, #160
	ldr	r2, .L11029+92
.LVL10747:
	str	ip, [sp, #12]
	bl	snprintf
.LVL10748:
	ldr	fp, [r5, #56]
.LVL10749:
.L10682:
.LBE22065:
.LBE22067:
.LBE22069:
.LBE22085:
.LBE22090:
.LBE22097:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10750:
	mov	r5, r0
.LVL10751:
	mov	r2, #40
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10752:
	bl	memset
.LVL10753:
	cmp	fp, #0
	cmpne	r5, fp
	bne	.L11019
.LVL10754:
.L10675:
	ldr	r3, [sp, #68]
	str	r5, [sp, #56]
	str	r3, [sp, #60]
	ldrh	r3, [r4, #8]
	ldr	r0, .L11029+96
	str	r3, [sp, #52]
	ldrh	r3, [r4, #10]
	str	r3, [sp, #48]
	ldrb	r3, [r4, #4]	@ zero_extendqisi2
	and	r3, r3, #15
	str	r3, [sp, #44]
	ldr	r3, [r4]
	vstr.64	d8, [sp, #24]
	vstr.64	d11, [sp, #16]
	vstr.64	d9, [sp, #8]
	vstr.64	d10, [sp]
	str	r3, [sp, #40]
	str	r7, [sp, #32]
	str	r6, [sp, #36]
	ldr	r3, [sp, #64]
	ldr	r2, [r9, #3512]
	ldr	r1, [r8, #348]
	bl	logInfo
.LVL10755:
.LBE22104:
	ldr	r3, [sp, #76]
	add	r7, r7, #1
.LVL10756:
	cmp	r7, r3
	bne	.L10700
	ldr	fp, [sp, #88]
	b	.L10665
.LVL10757:
.L10678:
.LBB22105:
.LBB22098:
.LBB22091:
.LBB22086:
.LBB22070:
.LBB22068:
.LBB22066:
	ldr	ip, .L11029+100
	cmp	r4, r1
	ldr	r3, .L11029+104
.LVL10758:
	moveq	r3, ip
	b	.L10679
.LVL10759:
.L10672:
.LBE22066:
.LBE22068:
.LBE22070:
.LBE22086:
	ldr	r3, .L11029+108
.LBE22091:
.LBE22098:
	mov	r2, #40
.LBB22099:
.LBB22092:
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
.LVL10760:
.LBE22092:
.LBE22099:
	ldr	r0, [sp, #68]
	mov	r1, #0
	bl	memset
.LVL10761:
	mov	r5, #0
	b	.L10675
.LVL10762:
.L11019:
	mov	r3, fp
	mov	r1, #40
	ldr	r2, .L11029+112
	ldr	r0, [sp, #68]
	bl	snprintf
.LVL10763:
	b	.L10675
.LVL10764:
.L10998:
.LBE22105:
.LBE22109:
.LBE22114:
.LBE22123:
.LBB22124:
.LBB21435:
.LBB21427:
	mov	r0, #1
	ldr	r2, [r5]
	strb	r0, [r3]
	ldr	r1, [r4]
	ldr	r0, .L11029+116
	bl	logWarn
.LVL10765:
	b	.L10711
.L10997:
.LBE21427:
	mov	r0, #16384
	bl	CtrGpu_canWrapCommandBuffer
.LVL10766:
	cmp	r0, #0
	beq	.L10707
	mov	r0, r10
	bl	flushVertexCache
.LVL10767:
.LBB21428:
.LBI21428:
.LBB21429:
	mov	r3, #0
	str	r3, [r9, #3544]
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10708
	mov	r1, #1
	mov	r0, r10
	bl	reserveGxCommands.part.0.constprop.0
.LVL10768:
.L10708:
.LBE21429:
.LBE21428:
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	bls	.L10702
	mov	r0, #0
	bl	C3D_FrameSplit
.LVL10769:
	bl	CtrGpu_wrapCommandBuffer
.LVL10770:
	mov	r1, #0
	ldr	r2, [sp, #100]
	ldr	r3, [r2, #792]
	add	r3, r3, #1
	str	r3, [r2, #792]
.LBB21430:
	ldr	r3, [r9, #3424]
.LBE21430:
	strb	r1, [r9, #3540]
.LBB21431:
	cmp	r3, r1
.LBE21431:
	strb	r1, [r9, #3552]
.LBB21432:
.LVL10771:
	beq	.L10709
	ldr	r2, [r9, #3420]
	add	r3, r3, r3, lsl #5
	add	r3, r2, r3, lsl #3
.LVL10772:
.L10710:
	strb	r1, [r2, #41]
	add	r2, r2, #264
	cmp	r3, r2
	bne	.L10710
.L10709:
.LBE21432:
.LVL10773:
.LBB21433:
.LBI21433:
.LBB21434:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10702
	mov	r0, r10
	bl	applyAllState
.LVL10774:
	b	.L10702
.LVL10775:
.L11000:
.LBE21434:
.LBE21433:
.LBE21435:
.LBE22124:
.LBB22125:
.LBI21711:
.LBB21884:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10776:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
	add	r0, r10, #15808
	lsrne	r3, r3, #5
.LVL10777:
.LBB21715:
.LBI21715:
.LBB21716:
.LBE21716:
.LBE21715:
	add	r0, r0, #56
.LBB21721:
.LBB21717:
	cmp	r1, r0
	moveq	r2, #0
	andne	r2, r3, #1
	add	r7, sp, #272
.LBE21717:
.LBE21721:
.LBB21722:
	mov	r5, #0
.LBE21722:
.LBB21735:
.LBB21736:
	mov	r4, r7
.LBE21736:
.LBE21735:
.LBB21738:
.LBB21718:
	ldr	lr, [r1, #12]
	rsb	r2, r2, #0
	bic	lr, lr, #6
	and	r2, r2, #6
.LBE21718:
.LBE21738:
	ldr	ip, [r8, #2324]
.LBB21739:
.LBB21719:
	orr	r2, r2, lr
.LBE21719:
.LBE21739:
	ldr	r0, [r8, #2328]
.LBB21740:
.LBB21720:
	str	r2, [r1, #12]
.LVL10778:
.LBE21720:
.LBE21740:
.LBB21741:
.LBI21741:
.LBB21742:
	ldr	r2, [ip, #12]
	rsb	r3, r3, #0
.LVL10779:
	and	r3, r3, #6
.LVL10780:
	bic	r2, r2, #6
	orr	r2, r2, r3
	str	r2, [ip, #12]
.LVL10781:
.LBE21742:
.LBE21741:
.LBB21743:
.LBI21735:
.LBB21737:
	ldr	r2, [r0, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r0, #12]
.LVL10782:
.LBE21737:
.LBE21743:
.LBB21744:
.LBB21723:
.LBB21724:
	str	r1, [sp, #72]
	str	r6, [sp, #76]
.LVL10783:
.L10726:
.LBE21724:
.LBE21723:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10784:
	mov	lr, r6
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21730:
.LBB21725:
	ldr	r2, .L11029+120
.LBE21725:
.LBE21730:
	str	r3, [lr]
.LBB21731:
.LBI21723:
.LBB21726:
	mov	r3, #0
.LBE21726:
.LBE21731:
	add	r4, r4, #20
.LBB21732:
.LBB21727:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21727:
.LBE21732:
	add	r5, r5, #1
.LVL10785:
	cmp	r5, #6
.LBB21733:
.LBB21728:
	strd	r2, [r4, #-8]
.LBE21728:
.LBE21733:
	add	r6, r6, #20
.LBB21734:
.LBB21729:
	str	r3, [r4, #-12]
.LBE21729:
.LBE21734:
.LVL10786:
	bne	.L10726
.LBE21744:
	ldrb	r2, [r8, #2320]	@ zero_extendqisi2
	ldrb	r3, [r8, #2396]	@ zero_extendqisi2
	cmp	r2, #1
	ldr	r1, [sp, #72]
	ldr	r6, [sp, #76]
	lsl	r3, r3, #24
.LVL10787:
	beq	.L11020
	cmp	r2, #4
	beq	.L11021
.LVL10788:
.LBB21745:
.LBI21745:
.LBB21746:
.LBE21746:
.LBE21745:
.LBB21748:
.LBB21749:
	mov	r2, #95
.LBE21749:
.LBE21748:
.LBB21752:
.LBB21753:
	str	r3, [sp, #344]
.LBE21753:
.LBE21752:
.LBB21755:
.LBB21756:
	mov	r3, #1
.LVL10789:
.LBE21756:
.LBE21755:
.LBB21759:
.LBB21750:
	add	r0, sp, #312
	strh	r2, [r0]	@ movhi
.LBE21750:
.LBE21759:
.LBB21760:
.LBB21757:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE21757:
.LBE21760:
.LBB21761:
.LBB21762:
	add	r2, sp, #340
	strh	r3, [r2]	@ movhi
.LBE21762:
.LBE21761:
.LBB21764:
.LBB21765:
	mov	r3, #239
	add	r2, sp, #332
	strh	r3, [r2]	@ movhi
.LBE21765:
.LBE21764:
.LBB21767:
.LBB21768:
	ldr	r3, [sp, #296]
.LBE21768:
.LBE21767:
.LBB21771:
.LBB21772:
	add	r0, sp, #316
.LBE21772:
.LBE21771:
.LBB21778:
.LBB21769:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #512
	str	r3, [sp, #296]
.LBE21769:
.LBE21778:
.LBB21779:
.LBB21773:
	add	r3, sp, #316
	ldrh	r2, [r3]
.LBE21773:
.LBE21779:
.LBB21780:
.LBB21781:
	add	r3, sp, #336
	ldrh	r3, [r3]
.LBE21781:
.LBE21780:
.LBB21786:
.LBB21774:
	bic	r2, r2, #4032
	bic	r2, r2, #15
.LBE21774:
.LBE21786:
.LBB21787:
.LBB21782:
	bic	r3, r3, #4048
.LBE21782:
.LBE21787:
.LBB21788:
.LBB21775:
	orr	r2, r2, #48
.LBE21775:
.LBE21788:
.LBB21789:
.LBB21783:
	bic	r3, r3, #15
.LBE21783:
.LBE21789:
.LBB21790:
.LBB21776:
	strh	r2, [r0]	@ movhi
.LBE21776:
.LBE21790:
.LBB21791:
.LBB21784:
	orr	r3, r3, #32
	add	r2, sp, #336
	strh	r3, [r2]	@ movhi
.LBE21784:
.LBE21791:
.LBB21792:
.LBB21747:
	ldr	r3, .L11029+124
	str	r3, [sp, #272]
.LVL10790:
.LBE21747:
.LBE21792:
.LBB21793:
.LBI21793:
.LBB21794:
	ldr	r3, .L11029+172
	str	r3, [sp, #280]
.LVL10791:
.LBE21794:
.LBE21793:
.LBB21795:
.LBI21795:
.LBB21796:
.LBE21796:
.LBE21795:
.LBB21798:
.LBI21767:
.LBB21770:
.LBE21770:
.LBE21798:
.LBB21799:
.LBI21799:
.LBB21800:
.LBE21800:
.LBE21799:
.LBB21802:
.LBB21797:
	ldr	r3, .L11029+128
	str	r3, [sp, #292]
.LBE21797:
.LBE21802:
.LBB21803:
.LBB21801:
	ldr	r3, .L11029+132
	str	r3, [sp, #300]
.LVL10792:
.LBE21801:
.LBE21803:
.LBB21804:
.LBI21748:
.LBB21751:
.LBE21751:
.LBE21804:
.LBB21805:
.LBI21771:
.LBB21777:
.LBE21777:
.LBE21805:
.LBB21806:
.LBI21755:
.LBB21758:
.LBE21758:
.LBE21806:
.LBB21807:
.LBI21764:
.LBB21766:
.LBE21766:
.LBE21807:
.LBB21808:
.LBI21780:
.LBB21785:
.LBE21785:
.LBE21808:
.LBB21809:
.LBI21761:
.LBB21763:
.LBE21763:
.LBE21809:
.LBB21810:
.LBI21752:
.LBB21754:
.L10728:
.LBE21754:
.LBE21810:
	ldr	r0, [r8, #2312]
	str	r1, [sp, #68]
	bl	C3D_BindProgram
.LVL10793:
.LBB21811:
.LBB21812:
.LBB21813:
.LBB21814:
.LBB21815:
.LBB21816:
	mov	lr, #1
.LBE21816:
.LBE21815:
.LBE21814:
.LBE21813:
	add	r0, r10, #22784
	ldrsb	r3, [r0, #12]
	ldr	ip, .L11029+136
	ldr	r2, .L11029+140
	ldr	r1, [sp, #68]
	add	ip, r3, ip
	add	r2, r2, r3, lsl #4
	add	r3, r0, #28
	add	r0, r0, #92
.LVL10794:
.L10730:
	vldr.32	s14, [r3]
	vldr.32	s15, [r3, #4]
	ldr	r5, [r3, #8]	@ float
	ldr	r4, [r3, #12]	@ float
.LVL10795:
.LBB21823:
.LBI21813:
.LBB21821:
.LBB21819:
.LBI21815:
.LBB21817:
.LBE21817:
.LBE21819:
.LBE21821:
.LBE21823:
.LBE21812:
	add	r3, r3, #16
.LVL10796:
	cmp	r3, r0
.LBB21825:
.LBB21824:
.LBB21822:
	vstr.32	s14, [r2, #12]
	vstr.32	s15, [r2, #8]
	str	r5, [r2, #4]	@ float
.LBB21820:
.LBB21818:
	strb	lr, [ip], #1
.LVL10797:
.LBE21818:
.LBE21820:
	str	r4, [r2], #16	@ float
.LVL10798:
.LBE21822:
.LBE21824:
.LBE21825:
	bne	.L10730
.LBE21811:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10799:
	mov	r0, #1
	ldr	r1, [r8, #2324]
	bl	C3D_TexBind
.LVL10800:
	mov	r0, #2
	ldr	r1, [r8, #2328]
	bl	C3D_TexBind
.LVL10801:
.LBB21826:
	mov	r4, #0
.LVL10802:
.L10731:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10803:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10804:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10805:
	bne	.L10731
.LBE21826:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10732
.LVL10806:
.LBB21827:
.LBI21827:
.LBB21828:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10732
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L11022
.LVL10807:
.L10732:
.LBE21828:
.LBE21827:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10808:
.L10733:
.LBB21829:
	mov	r4, #0
.LVL10809:
.L10734:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10810:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10811:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10812:
	bne	.L10734
	b	.L10991
.LVL10813:
.L10720:
.LBE21829:
.LBE21884:
.LBE22125:
.LBB22126:
.LBB21710:
	mov	r5, #1
	mov	r2, r4
	mov	r4, #0
.LVL10814:
	mov	r3, #7
	mov	r1, r4
	mov	r0, r4
	strd	r4, [sp]
	bl	C3D_AlphaBlend
.LVL10815:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10816:
	mov	r2, r5
	mov	r3, r4
	mov	r1, r4
	mov	r0, r4
	str	r4, [sp, #4]
	str	r5, [sp]
	bl	C3D_AlphaBlend
.LVL10817:
	b	.L10721
.LVL10818:
.L11016:
	add	r1, r10, #29184
	add	r1, r1, #120
	bl	C3D_TexBind
.LVL10819:
	b	.L10718
.LVL10820:
.L10823:
.LBE21710:
.LBE22126:
.LBB22127:
.LBB22115:
.LBB22110:
.LBB22106:
.LBB22100:
.LBB22093:
.LBB22087:
.LBB22082:
.LBB22077:
	mov	r0, #120
	mov	fp, #0
.LVL10821:
.L10687:
	ldrb	r2, [r5, #22]	@ zero_extendqisi2
.LVL10822:
	add	r3, r5, fp
	ldrb	ip, [r3, #76]	@ zero_extendqisi2
	ldrb	lr, [r5, #20]	@ zero_extendqisi2
	ldr	r3, .L11029+152
	cmp	r2, #0
	ldr	r1, .L11029+156
	moveq	r1, r3
	cmp	lr, #0
	ldr	r2, .L11029+160
	moveq	r2, r3
	cmp	ip, #0
	ldr	lr, .L11029+164
	movne	lr, r3
	ldmib	r5, {r3, ip}
	str	lr, [sp, #84]
	ldr	lr, [r5, #84]
	str	lr, [sp, #36]
	ldrsh	lr, [r5, #14]
	str	lr, [sp, #32]
	ldrsh	lr, [r5, #12]
	str	lr, [sp, #28]
	ldrsh	lr, [r5, #18]
	str	lr, [sp, #24]
	ldrsh	lr, [r5, #16]
	str	r0, [sp, #4]
	str	lr, [sp, #20]
	ldr	lr, [sp, #84]
	str	r1, [sp, #8]
	str	r2, [sp, #12]
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L11029+168
	str	ip, [sp]
	str	lr, [sp, #16]
	add	r5, r5, fp, lsl #2
.LVL10823:
	bl	snprintf
.LVL10824:
	ldr	fp, [r5, #92]
.LVL10825:
	b	.L10682
.LVL10826:
.L11020:
.LBE22077:
.LBE22082:
.LBE22087:
.LBE22093:
.LBE22100:
.LBE22106:
.LBE22110:
.LBE22115:
.LBE22127:
.LBB22128:
.LBB21885:
.LBB21830:
.LBI21830:
.LBB21831:
.LBE21831:
.LBE21830:
.LBB21833:
.LBI21833:
.LBB21834:
.LBE21834:
.LBE21833:
.LBB21837:
.LBI21837:
.LBB21838:
.LBE21838:
.LBE21837:
.LBB21840:
.LBB21841:
	str	r3, [sp, #304]
.LBE21841:
.LBE21840:
.LBB21843:
.LBB21835:
	ldr	r3, [sp, #276]
.LVL10827:
.LBE21835:
.LBE21843:
.LBB21844:
.LBB21845:
	add	r2, sp, #296
.LBE21845:
.LBE21844:
.LBB21848:
.LBB21836:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #276]
.LBE21836:
.LBE21848:
.LBB21849:
.LBB21846:
	add	r3, sp, #296
	ldrh	r3, [r3]
	bic	r3, r3, #4048
	bic	r3, r3, #15
	orr	r3, r3, #32
	strh	r3, [r2]	@ movhi
.LBE21846:
.LBE21849:
.LBB21850:
.LBB21839:
	ldr	r3, .L11029+172
	str	r3, [sp, #280]
.LVL10828:
.LBE21839:
.LBE21850:
.LBB21851:
.LBI21851:
.LBB21852:
.LBE21852:
.LBE21851:
.LBB21854:
.LBB21855:
	str	r3, [sp, #300]
.LBE21855:
.LBE21854:
.LBB21857:
.LBB21832:
	ldr	r3, .L11029+176
	str	r3, [sp, #272]
.LBE21832:
.LBE21857:
.LBB21858:
.LBB21853:
	ldr	r3, .L11029+180
	str	r3, [sp, #292]
.LVL10829:
.LBE21853:
.LBE21858:
.LBB21859:
.LBI21844:
.LBB21847:
.LBE21847:
.LBE21859:
.LBB21860:
.LBI21854:
.LBB21856:
.LBE21856:
.LBE21860:
.LBB21861:
.LBI21840:
.LBB21842:
	b	.L10728
.LVL10830:
.L11002:
.LBE21842:
.LBE21861:
.LBE21885:
.LBE22128:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawShoujoBatch
.LVL10831:
	b	.L10712
.L11003:
.LVL10832:
.LBB22129:
.LBI22129:
.LBB22130:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r6, [fp, #3644]
.LVL10833:
	cmp	r3, #0
	beq	.L10740
.LVL10834:
	cmp	r3, #2
	bne	.L10742
.LVL10835:
.L10741:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r6, r3
	movne	r3, #6
	moveq	r3, #0
.L10743:
.LVL10836:
.LBB22131:
.LBI22131:
.LBB22132:
.LBE22132:
.LBE22131:
.LBB22134:
	mov	r5, #0
	add	r2, sp, #272
.LBE22134:
.LBB22143:
.LBB22133:
	mov	r4, r2
	str	r2, [sp, #72]
	ldr	r2, [r6, #12]
	add	r7, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r7, [sp, #68]
	str	r3, [r6, #12]
.LVL10837:
.LBE22133:
.LBE22143:
.LBB22144:
.L10744:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10838:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB22135:
.LBB22136:
	ldr	r2, .L11031+4
.LBE22136:
.LBE22135:
	str	r3, [lr]
.LBB22140:
.LBI22135:
.LBB22137:
	mov	r3, #0
.LBE22137:
.LBE22140:
	add	r4, r4, #20
.LBB22141:
.LBB22138:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE22138:
.LBE22141:
	add	r5, r5, #1
.LVL10839:
	cmp	r5, #6
.LBB22142:
.LBB22139:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE22139:
.LBE22142:
.LVL10840:
	bne	.L10744
.LBE22144:
.LVL10841:
.LBB22145:
.LBI22145:
.LBB22146:
.LBE22146:
.LBE22145:
.LBB22149:
.LBB22147:
	ldr	r3, .L11031+8
.LBE22147:
.LBE22149:
	ldr	r0, [r8, #2312]
.LBB22150:
.LBB22148:
	str	r3, [sp, #272]
.LVL10842:
.LBE22148:
.LBE22150:
.LBB22151:
.LBI22151:
.LBB22152:
	ldr	r3, .L11031+12
	str	r3, [sp, #280]
.LVL10843:
.LBE22152:
.LBE22151:
	bl	C3D_BindProgram
.LVL10844:
.LBB22153:
	mov	ip, #0
.LBB22154:
.LBB22155:
.LBB22156:
.LBB22157:
.LBB22158:
	mov	lr, #1
.LBE22158:
.LBE22157:
.LBE22156:
.LBE22155:
	add	r3, r10, #22784
	ldrsb	r3, [r3, #12]
	ldr	r0, .L11031+16
	ldr	r2, .L11031+20
	add	r0, r3, r0
	add	r2, r2, r3, lsl #4
.LVL10845:
.L10745:
	and	r3, ip, #1
	add	r3, r10, r3, lsl #4
	add	r3, r3, #22528
	ldr	r5, [r3, #116]	@ float
	ldr	r4, [r3, #120]	@ float
	ldr	r1, [r3, #124]	@ float
.LBE22154:
	add	ip, ip, #1
.LVL10846:
.LBB22165:
	ldr	r3, [r3, #128]	@ float
.LBE22165:
	cmp	ip, #4
.LBB22166:
.LVL10847:
.LBB22164:
.LBI22155:
.LBB22163:
.LBB22161:
.LBI22157:
.LBB22159:
.LBE22159:
.LBE22161:
	str	r5, [r2, #12]	@ float
	str	r4, [r2, #8]	@ float
	str	r1, [r2, #4]	@ float
.LBB22162:
.LBB22160:
	strb	lr, [r0], #1
.LVL10848:
.LBE22160:
.LBE22162:
	str	r3, [r2], #16	@ float
.LVL10849:
.LBE22163:
.LBE22164:
.LBE22166:
	bne	.L10745
.LBE22153:
.LBB22167:
	mov	r4, #0
.LBE22167:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10850:
	mov	r1, r6
	mov	r0, #1
	bl	C3D_TexBind
.LVL10851:
.LBB22168:
	ldr	r5, [sp, #72]
.LVL10852:
.L10746:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10853:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10854:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10855:
	bne	.L10746
.LBE22168:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10747
.LVL10856:
.LBB22169:
.LBI22169:
.LBB22170:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10747
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L11023
.LVL10857:
.L10747:
.LBE22170:
.LBE22169:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10858:
.L10748:
.LBB22171:
	mov	r4, #0
.LVL10859:
.L10749:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10860:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10861:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10862:
	bne	.L10749
	b	.L10992
.LVL10863:
.L10740:
.LBE22171:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10741
.LVL10864:
.L10742:
.LBE22130:
.LBE22129:
.LBB22175:
.LBB21886:
.LBB21862:
	mov	r3, #0
	b	.L10743
.LVL10865:
.L11005:
.LBE21862:
.LBE21886:
.LBE22175:
.LBB22176:
.LBI22176:
.LBB22177:
.LBB22178:
	mov	r7, r4
	add	r2, sp, #272
.LBE22178:
	mov	r4, r2
.LBB22187:
.LBB22179:
.LBB22180:
	mov	r5, r7
	add	r3, sp, #152
.LBE22180:
.LBE22179:
.LBE22187:
	ldr	r6, [fp, #3644]
.LVL10866:
.LBB22188:
	str	r3, [sp, #76]
	str	r2, [sp, #72]
.LBE22188:
	str	r3, [sp, #68]
.LVL10867:
.L10761:
.LBB22189:
	mov	r0, r7
	bl	C3D_GetTexEnv
.LVL10868:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r4, r4, #20
	str	r3, [lr]
.LBB22184:
.LBI22179:
.LBB22181:
	ldr	r3, .L11031+4
.LBE22181:
.LBE22184:
	add	r7, r7, #1
.LVL10869:
.LBB22185:
.LBB22182:
	str	r3, [r4, #-20]
	mvn	r3, #0
.LBE22182:
.LBE22185:
	cmp	r7, #6
.LBB22186:
.LBB22183:
	stmdb	r4, {r3, r5}
	str	r5, [r4, #-16]
	str	r5, [r4, #-12]
.LBE22183:
.LBE22186:
.LVL10870:
	bne	.L10761
.LBE22189:
	ldrb	r7, [r8, #2401]	@ zero_extendqisi2
.LVL10871:
	cmp	r7, #1
	beq	.L11024
	cmp	r7, #2
	str	r5, [sp]
	beq	.L11025
.LVL10872:
.LBB22190:
.LBI22190:
.LBB22191:
.LBE22191:
.LBE22190:
.LBB22194:
.LBI22194:
.LBB22195:
	mov	r4, #1
.LBE22195:
.LBE22194:
	mov	r1, #0
.LBB22198:
.LBB22192:
	ldr	r3, .L11031+24
.LBE22192:
.LBE22198:
.LBB22199:
.LBB22196:
	add	r0, sp, #280
.LBE22196:
.LBE22199:
	mov	r2, #4
.LBB22200:
.LBB22193:
	str	r3, [sp, #272]
.LBE22193:
.LBE22200:
	str	r4, [sp, #4]
	mov	r3, #2
.LBB22201:
.LBB22197:
	strh	r4, [r0]	@ movhi
.LVL10873:
.LBE22197:
.LBE22201:
	mov	r0, r1
	bl	C3D_AlphaBlend
.LVL10874:
	ldr	r6, [sp, #100]
.LVL10875:
	add	r5, r10, #22784
	ldr	r0, [r6, #536]
	bl	C3D_BindProgram
.LVL10876:
.LBB22202:
.LBB22203:
	mov	r1, #1065353216
	mov	r2, #0
.LBE22203:
.LBE22202:
	add	ip, r6, #540
	ldrsb	ip, [ip]
.LVL10877:
.LBB22213:
.LBI22202:
.LBB22210:
.LBB22204:
.LBI22204:
.LBB22205:
.LBE22205:
.LBE22204:
	ldr	r3, .L11031+20
.LBB22208:
.LBB22206:
	ldr	lr, .L11031+16
.LBE22206:
.LBE22208:
	add	r3, r3, ip, lsl #4
.LBE22210:
.LBE22213:
	mov	r0, #0
.LBB22214:
.LBB22211:
	str	r1, [r3, #12]	@ float
	str	r1, [r3, #8]	@ float
.LBE22211:
.LBE22214:
	add	r1, r5, #112
.LBB22215:
.LBB22212:
.LBB22209:
.LBB22207:
	strb	r4, [lr, ip]
.LVL10878:
.LBE22207:
.LBE22209:
	str	r2, [r3, #4]	@ float
	str	r2, [r3]	@ float
.LVL10879:
.LBE22212:
.LBE22215:
	bl	C3D_TexBind
.LVL10880:
	mov	r0, r4
	add	r1, r5, #136
	bl	C3D_TexBind
.LVL10881:
.L10765:
.LBB22216:
	mov	r4, #0
	ldr	r5, [sp, #72]
.LVL10882:
.L10767:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10883:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10884:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10885:
	bne	.L10767
.LBE22216:
.LBB22217:
	mov	r4, #0
.LVL10886:
.LBE22217:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10887:
.LBB22218:
	ldr	r5, [sp, #76]
.LVL10888:
.L10768:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10889:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10890:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10891:
	bne	.L10768
.LBE22218:
	cmp	r7, #2
	beq	.L10769
.LVL10892:
.LBB22219:
	mov	r1, #0
	ldr	r3, .L11031+28
.LBE22219:
	ldr	r0, [fp, #3768]
.LBB22220:
	str	r1, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10893:
	str	r1, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10894:
.LBE22220:
	bl	C3D_BindProgram
.LVL10895:
.L10769:
	ldrb	r3, [r8, #2401]	@ zero_extendqisi2
	cmp	r3, #1
	beq	.L10770
	mov	r0, r10
	bl	applyBlend
.LVL10896:
.L10770:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L10712
.L11004:
.LBE22177:
.LBE22176:
.LVL10897:
.LBB22303:
.LBI22303:
.LBB22304:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10898:
	cmp	r3, #0
	beq	.L10751
.LVL10899:
	cmp	r3, #2
	bne	.L10753
.LVL10900:
.L10752:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r1, r3
	movne	r3, #6
	moveq	r3, #0
.L10754:
.LVL10901:
.LBB22305:
.LBI22305:
.LBB22306:
	add	r7, sp, #272
.LBE22306:
.LBE22305:
.LBB22308:
	mov	r5, #0
.LBE22308:
.LBB22317:
.LBB22307:
	mov	r4, r7
	ldr	r2, [r1, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r1, #12]
.LVL10902:
.LBE22307:
.LBE22317:
.LBB22318:
.L10755:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10903:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB22309:
.LBB22310:
	ldr	r2, .L11031+4
.LBE22310:
.LBE22309:
	str	r3, [lr]
.LBB22314:
.LBI22309:
.LBB22311:
	mov	r3, #0
.LBE22311:
.LBE22314:
	add	r4, r4, #20
.LBB22315:
.LBB22312:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE22312:
.LBE22315:
	add	r5, r5, #1
.LVL10904:
	cmp	r5, #6
.LBB22316:
.LBB22313:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE22313:
.LBE22316:
.LVL10905:
	bne	.L10755
.LBE22318:
.LVL10906:
.LBB22319:
.LBI22319:
.LBB22320:
.LBE22320:
.LBE22319:
.LBB22322:
.LBI22322:
.LBB22323:
.LBE22323:
.LBE22322:
.LBB22325:
.LBI22325:
.LBB22326:
.LBE22326:
.LBE22325:
.LBB22329:
.LBB22330:
	mov	r1, #62
.LBE22330:
.LBE22329:
.LBB22333:
.LBB22327:
	mov	r3, #2
.LBE22327:
.LBE22333:
.LBB22334:
.LBB22335:
	mov	r2, #253
.LBE22335:
.LBE22334:
.LBB22338:
.LBB22331:
	add	r0, sp, #292
	strh	r1, [r0]	@ movhi
.LBE22331:
.LBE22338:
.LBB22339:
.LBB22328:
	add	r1, sp, #288
	strh	r3, [r1]	@ movhi
.LVL10907:
.LBE22328:
.LBE22339:
.LBB22340:
.LBB22341:
	add	r1, sp, #308
	strh	r3, [r1]	@ movhi
.LBE22341:
.LBE22340:
.LBB22343:
.LBB22336:
	add	r1, sp, #312
	strh	r2, [r1]	@ movhi
.LBE22336:
.LBE22343:
.LBB22344:
.LBB22345:
	add	r1, sp, #372
	strh	r2, [r1, #2]	@ movhi
.LBE22345:
.LBE22344:
.LBB22348:
.LBB22349:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE22349:
.LBE22348:
.LBB22351:
.LBB22352:
	add	r2, sp, #328
	strh	r3, [r2]	@ movhi
.LBE22352:
.LBE22351:
.LBB22354:
.LBB22355:
	mov	r3, #5
	add	r2, sp, #300
	strh	r3, [r2]	@ movhi
.LBE22355:
.LBE22354:
.LBB22357:
.LBB22358:
	ldr	r3, [sp, #336]
.LBE22358:
.LBE22357:
.LBB22361:
	mov	r4, #0
.LBE22361:
.LBB22362:
.LBB22359:
	bic	r3, r3, #16449536
	bic	r3, r3, #53248
	orr	r3, r3, #270336
	str	r3, [sp, #336]
.LBE22359:
.LBE22362:
.LBB22363:
.LBB22364:
	ldr	r3, [sp, #376]
.LBE22364:
.LBE22363:
.LBB22367:
.LBB22346:
	add	r1, r1, #2
.LBE22346:
.LBE22367:
.LBB22368:
.LBB22365:
	bic	r3, r3, #16646144
	bic	r3, r3, #61440
	orr	r3, r3, #65536
	str	r3, [sp, #376]
.LBE22365:
.LBE22368:
.LBB22369:
.LBB22370:
	ldr	r3, [sp, #356]
	and	r3, r3, #-16777216
	orr	r3, r3, #25088
	str	r3, [sp, #356]
.LBE22370:
.LBE22369:
.LBB22372:
.LBB22373:
	ldr	r3, .L11031+32
	str	r3, [sp, #340]
.LBE22373:
.LBE22372:
.LBB22375:
.LBB22376:
	str	r3, [sp, #348]
.LBE22376:
.LBE22375:
.LBB22378:
.LBB22321:
	ldr	r3, .L11031+36
	str	r3, [sp, #272]
.LVL10908:
.LBE22321:
.LBE22378:
.LBB22379:
.LBB22324:
	ldr	r3, .L11031+40
	str	r3, [sp, #280]
.LVL10909:
.LBE22324:
.LBE22379:
.LBB22380:
.LBI22380:
.LBB22381:
	ldr	r3, [r8, #2284]
	str	r3, [sp, #284]
.LVL10910:
.LBE22381:
.LBE22380:
.LBB22382:
.LBI22329:
.LBB22332:
.LBE22332:
.LBE22382:
.LBB22383:
.LBI22354:
.LBB22356:
.LBE22356:
.LBE22383:
.LBB22384:
.LBI22340:
.LBB22342:
.LBE22342:
.LBE22384:
.LBB22385:
.LBI22385:
.LBB22386:
	ldr	r3, [r8, #2288]
	str	r3, [sp, #304]
.LVL10911:
.LBE22386:
.LBE22385:
.LBB22387:
.LBI22334:
.LBB22337:
.LBE22337:
.LBE22387:
.LBB22388:
.LBI22348:
.LBB22350:
.LBE22350:
.LBE22388:
.LBB22389:
.LBI22351:
.LBB22353:
.LBE22353:
.LBE22389:
.LBB22390:
.LBI22390:
.LBB22391:
.LBE22391:
.LBE22390:
.LBB22393:
.LBI22372:
.LBB22374:
.LBE22374:
.LBE22393:
.LBB22394:
.LBI22375:
.LBB22377:
.LBE22377:
.LBE22394:
.LBB22395:
.LBI22357:
.LBB22360:
.LBE22360:
.LBE22395:
.LBB22396:
.LBI22396:
.LBB22397:
.LBE22397:
.LBE22396:
.LBB22399:
.LBI22369:
.LBB22371:
.LBE22371:
.LBE22399:
.LBB22400:
.LBI22400:
.LBB22401:
.LBE22401:
.LBE22400:
.LBB22403:
.LBB22392:
	ldr	r3, .L11031+44
	str	r3, [sp, #332]
.LBE22392:
.LBE22403:
.LBB22404:
.LBB22398:
	add	r3, r3, #3552
	add	r3, r3, #4
	str	r3, [sp, #352]
.LBE22398:
.LBE22404:
.LBB22405:
.LBB22402:
	ldr	r3, .L11031+48
	str	r3, [sp, #360]
.LVL10912:
.LBE22402:
.LBE22405:
.LBB22406:
.LBI22406:
.LBB22407:
.LBE22407:
.LBE22406:
.LBB22409:
.LBI22409:
.LBB22410:
	ldr	r3, [r8, #2292]
	str	r3, [sp, #364]
.LVL10913:
.LBE22410:
.LBE22409:
.LBB22411:
.LBI22411:
.LBB22412:
.LBE22412:
.LBE22411:
.LBB22414:
.LBI22344:
.LBB22347:
.LBE22347:
.LBE22414:
.LBB22415:
.LBI22363:
.LBB22366:
.LBE22366:
.LBE22415:
.LBB22416:
.LBB22408:
	ldr	r3, .L11031+52
	str	r3, [sp, #370]	@ unaligned
.LBE22408:
.LBE22416:
.LBB22417:
.LBB22413:
	ldr	r3, .L11031+12
	str	r3, [sp, #380]
.LVL10914:
.LBE22413:
.LBE22417:
.LBB22418:
.L10756:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10915:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10916:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10917:
	bne	.L10756
.LBE22418:
	mov	r1, #1
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10918:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10757
.LVL10919:
.LBB22419:
.LBI22419:
.LBB22420:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10757
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L11026
.LVL10920:
.L10757:
.LBE22420:
.LBE22419:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10921:
.L10758:
	mov	r0, #3
	ldrb	r1, [r8, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10922:
.LBB22421:
	mov	r4, #0
.LVL10923:
.L10759:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10924:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10925:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10926:
	bne	.L10759
	b	.L10770
.LVL10927:
.L11021:
.LBE22421:
.LBE22304:
.LBE22303:
.LBB22424:
.LBB21887:
.LBB21863:
.LBI21863:
.LBB21864:
.LBE21864:
.LBE21863:
.LBB21866:
.LBB21867:
	ldr	r3, [sp, #296]
.LVL10928:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #296]
.LVL10929:
.LBE21867:
.LBE21866:
.LBB21869:
.LBB21870:
	ldr	r3, .L11031+12
	str	r3, [sp, #280]
.LBE21870:
.LBE21869:
.LBB21872:
.LBB21873:
	str	r3, [sp, #300]
.LBE21873:
.LBE21872:
.LBB21875:
.LBB21865:
	ldr	r3, .L11031+56
	str	r3, [sp, #272]
.LVL10930:
.LBE21865:
.LBE21875:
.LBB21876:
.LBI21869:
.LBB21871:
.LBE21871:
.LBE21876:
.LBB21877:
.LBI21877:
.LBB21878:
.LBE21878:
.LBE21877:
.LBB21880:
.LBI21866:
.LBB21868:
.LBE21868:
.LBE21880:
.LBB21881:
.LBI21872:
.LBB21874:
.LBE21874:
.LBE21881:
.LBB21882:
.LBB21879:
	ldr	r3, .L11031+60
	str	r3, [sp, #292]
	b	.L10728
.LVL10931:
.L11022:
.LBE21879:
.LBE21882:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10932:
	b	.L10733
.LVL10933:
.L11018:
.LBE21887:
.LBE22424:
	bl	drawHologramBatch
.LVL10934:
	b	.L10712
.LVL10935:
.L11017:
	bl	drawTexScrollBatch
.LVL10936:
	b	.L10712
.LVL10937:
.L11011:
.LBB22425:
.LBB22116:
.LBB22111:
.LBB22107:
.LBB22101:
.LBB22094:
.LBB22088:
.LBB22083:
.LBB22078:
	mov	r0, #121
	mov	fp, #1
	b	.L10687
.LVL10938:
.L10980:
.LBE22078:
.LBE22083:
.LBE22088:
.LBE22094:
.LBE22101:
.LBE22107:
.LBE22111:
.LBE22116:
.LBE22425:
.LBB22426:
.LBB21987:
.LBB21986:
.LBB21947:
.LBB21945:
	cmp	r3, #255
.LBB21942:
.LBB21937:
.LBB21932:
.LBB21929:
	movne	r5, #255
.LBE21929:
.LBE21932:
.LBE21937:
.LBE21942:
	bne	.L10810
.LVL10939:
.L10786:
.LBB21943:
.LBB21938:
.LBB21933:
.LBB21930:
	mov	r3, #-16777216
	b	.L10811
.LVL10940:
.L10979:
.LBE21930:
.LBE21933:
.LBE21938:
.LBE21943:
	cmp	r3, #0
	bne	.L10810
.LVL10941:
.L10784:
.LBB21944:
.LBB21939:
.LBB21934:
.LBB21931:
	mov	r3, #0
	b	.L10811
.LVL10942:
.L11007:
.LBE21931:
.LBE21934:
.LBE21939:
.LBE21944:
.LBE21945:
.LBE21947:
.LBE21986:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10943:
	b	.L10790
.LVL10944:
.L10751:
.LBE21987:
.LBE22426:
.LBB22427:
.LBB22422:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10752
.LVL10945:
.L10753:
.LBE22422:
.LBE22427:
.LBB22428:
.LBB22173:
.LBB22172:
	mov	r3, #0
	b	.L10754
.LVL10946:
.L10667:
.LBE22172:
.LBE22173:
.LBE22428:
.LBB22429:
.LBB22117:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	movne	r1, #1
	strne	r1, [sp, #76]
	bne	.L10669
	b	.L10665
.LVL10947:
.L10817:
.LBB22112:
	mov	r1, #1
	b	.L10668
.LVL10948:
.L10772:
.LBE22112:
.LBE22117:
.LBE22429:
.LBB22430:
	cmp	r3, #0
	beq	.L10792
.LVL10949:
	cmp	r3, #2
	bne	.L10794
.LVL10950:
.L10793:
	add	r3, r10, #15808
	add	r3, r3, #56
	subs	r3, r7, r3
	movne	r3, #1
.L10795:
.LVL10951:
.LBB22431:
.LBI22431:
.LBB22432:
	ldr	r2, [r7, #12]
.LBE22432:
.LBE22431:
	ldrb	r5, [fp, #3772]	@ zero_extendqisi2
.LBB22435:
.LBB22433:
	rsb	r3, r3, #0
.LVL10952:
	and	r3, r3, #6
.LVL10953:
	bic	r2, r2, #6
	orr	r3, r2, r3
.LBE22433:
.LBE22435:
	cmp	r5, #0
.LBB22436:
.LBB22434:
	str	r3, [r7, #12]
.LVL10954:
.LBE22434:
.LBE22436:
	beq	.L10796
	ldr	r2, [fp, #3768]
	ldr	r3, [fp, #424]
	cmp	r2, r3
	beq	.L10797
.LVL10955:
.LBB22437:
	ldr	r3, .L11031+64
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L11027
.L10798:
.LBE22437:
	ldr	r0, [fp, #424]
	bl	C3D_BindProgram
.LVL10956:
.L10796:
	mov	r4, r5
.L10797:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	sub	r3, r3, #12
	cmp	r3, #1
	bls	.L10799
.L10801:
	mov	r6, #1
.L10800:
.LVL10957:
.LBB22438:
	mov	r5, #0
.LBB22439:
	add	r7, r10, #20992
	add	r7, r7, #124
.LVL10958:
.L10807:
.LBE22439:
	cmp	r6, #1
	beq	.L10802
.LBB22440:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10959:
	ldrb	r2, [r7, r5]	@ zero_extendqisi2
	mov	r1, #1
	cmp	r2, #0
	movne	r2, #1
	lslne	r2, r2, r5
	cmp	r5, #0
	ldrbeq	r3, [r8, #639]	@ zero_extendqisi2
	mov	r0, #0
	orreq	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10960:
.L10802:
.LBE22440:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3644]
	cmp	r3, #0
	beq	.L10805
.LVL10961:
.LBB22441:
.LBI22441:
.LBB22442:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10805
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L11028
.LVL10962:
.L10805:
.LBE22442:
.LBE22441:
	mov	r0, r10
	ldr	r3, [sp, #64]
	ldr	r2, [fp, #3608]
	bl	drawWithTexture
.LVL10963:
.L10806:
	add	r5, r5, #1
.LVL10964:
	cmp	r6, r5
	bne	.L10807
.LBE22438:
	cmp	r6, #1
	beq	.L10808
	mov	r5, #0
.LVL10965:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10966:
.LBB22443:
.LBI22443:
.LBB22444:
	mov	r1, #1
	ldrb	r2, [r8, #638]	@ zero_extendqisi2
	ldrb	r3, [r8, #637]	@ zero_extendqisi2
	lsl	r2, r2, #2
	orr	r2, r2, r3, lsl r1
	ldrb	r3, [r8, #636]	@ zero_extendqisi2
	mov	r0, r5
	orr	r2, r2, r3
	ldrb	r3, [r8, #639]	@ zero_extendqisi2
	orr	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10967:
.L10808:
.LBE22444:
.LBE22443:
	cmp	r4, #0
	beq	.L10712
	ldr	r0, [fp, #3768]
	bl	C3D_BindProgram
.LVL10968:
	b	.L10712
.LVL10969:
.L11028:
.LBB22445:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10970:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawBothEyes
.LVL10971:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L10806
.LVL10972:
.L10799:
.LBE22445:
	ldrb	r3, [r8, #1624]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10801
	ldrb	r3, [r8, #1625]	@ zero_extendqisi2
	cmp	r3, #0
	moveq	r6, #3
	movne	r6, #1
	b	.L10800
.LVL10973:
.L10792:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10793
.LVL10974:
.L10794:
	mov	r3, #0
	b	.L10795
.LVL10975:
.L11027:
.LBB22446:
	mov	r2, #1
	ldr	r0, .L11031+68
	strb	r2, [r3]
	bl	logWarn
.LVL10976:
	b	.L10798
.LVL10977:
.L11006:
.LBE22446:
.LBE22430:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawMultiBatch
.LVL10978:
	b	.L10712
.LVL10979:
.L11025:
.LBB22447:
.LBB22302:
.LBB22221:
.LBI22221:
.LBB22222:
.LBE22222:
.LBE22221:
	mov	r3, #1
	mov	r1, #0
	mov	r2, r3
	mov	r0, r1
	str	r3, [sp, #4]
.LBB22224:
.LBB22223:
	str	r5, [sp, #272]
.LVL10980:
.LBE22223:
.LBE22224:
	bl	C3D_AlphaBlend
.LVL10981:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10982:
	b	.L10765
.L11024:
.LBB22225:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBB22226:
.LBB22227:
	mov	r2, #8
.LBE22227:
.LBE22226:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
.LBB22230:
.LBB22231:
	mov	r4, #1
.LBE22231:
.LBE22230:
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB22234:
.LBB22235:
	ldr	r1, [r6, #12]
.LBE22235:
.LBE22234:
	lsrne	r3, r3, #5
.LVL10983:
.LBB22237:
.LBI22234:
.LBB22236:
	rsb	r3, r3, #0
.LVL10984:
	bic	r1, r1, #6
	and	r3, r3, #6
.LVL10985:
	orr	r3, r1, r3
	str	r3, [r6, #12]
.LVL10986:
.LBE22236:
.LBE22237:
.LBB22238:
.LBI22238:
.LBB22239:
.LBE22239:
.LBE22238:
.LBB22241:
.LBI22230:
.LBB22232:
.LBE22232:
.LBE22241:
	ldrb	r3, [r8, #2412]	@ zero_extendqisi2
	lsl	r3, r3, r2
	orr	r3, r3, #-16777216
.LBB22242:
.LBB22243:
	str	r3, [sp, #324]
.LBE22243:
.LBE22242:
.LBB22245:
.LBB22240:
	ldr	r3, .L11031+72
	str	r3, [sp, #272]
.LBE22240:
.LBE22245:
.LBB22246:
.LBB22233:
	add	r3, sp, #280
	strh	r4, [r3]	@ movhi
.LVL10987:
.LBE22233:
.LBE22246:
.LBB22247:
.LBI22247:
.LBB22248:
.LBE22248:
.LBE22247:
.LBB22251:
.LBB22228:
	add	r3, sp, #300
	strh	r2, [r3]	@ movhi
.LBE22228:
.LBE22251:
.LBB22252:
.LBB22253:
	add	r3, sp, #320
	strh	r2, [r3]	@ movhi
.LBE22253:
.LBE22252:
.LBB22255:
.LBB22249:
	ldr	r3, .L11031+76
.LBE22249:
.LBE22255:
.LBB22256:
.LBB22257:
	add	r2, sp, #292
.LBE22257:
.LBE22256:
.LBB22259:
.LBB22250:
	str	r3, [sp, #284]
.LVL10988:
.LBE22250:
.LBE22259:
.LBB22260:
.LBI22256:
.LBB22258:
	ldr	r3, .L11031+80
	strh	r3, [r2]	@ movhi
.LVL10989:
.LBE22258:
.LBE22260:
.LBB22261:
.LBI22226:
.LBB22229:
.LBE22229:
.LBE22261:
.LBB22262:
.LBI22262:
.LBB22263:
	ldr	r3, .L11031+84
.LBE22263:
.LBE22262:
.LBB22265:
.LBB22266:
	add	r2, sp, #312
.LVL10990:
.LBE22266:
.LBE22265:
.LBB22268:
.LBB22264:
	str	r3, [sp, #304]
.LVL10991:
.LBE22264:
.LBE22268:
.LBB22269:
.LBI22265:
.LBB22267:
	ldr	r3, .L11031+88
	strh	r3, [r2]	@ movhi
.LVL10992:
.LBE22267:
.LBE22269:
.LBB22270:
.LBI22252:
.LBB22254:
.LBE22254:
.LBE22270:
.LBB22271:
.LBI22242:
.LBB22244:
.LBE22244:
.LBE22271:
.LBB22272:
.LBI22272:
.LBB22273:
	ldr	r3, .L11031+4
	str	r3, [sp, #332]
.LVL10993:
.LBE22273:
.LBE22272:
.LBB22274:
.LBI22274:
.LBB22275:
	ldr	r3, .L11031+12
	str	r3, [sp, #340]
.LVL10994:
.LBE22275:
.LBE22274:
	ldr	r3, [sp, #100]
	ldr	r0, [r3, #536]
	bl	C3D_BindProgram
.LVL10995:
	add	r3, r8, #2400
.LBB22276:
.LBB22277:
	mov	lr, #1065353216
.LBE22277:
.LBE22276:
	vldr.32	s15, [r3, #8]
.LBB22288:
.LBB22282:
	vldr.32	s13, .L11031
.LBE22282:
.LBE22288:
	vldr.32	s14, [r3, #4]
.LVL10996:
	ldr	r3, [sp, #100]
.LBB22289:
.LBB22283:
	ldr	r2, .L11031+20
.LBE22283:
.LBE22289:
	add	ip, r3, #540
	ldrsb	r3, [ip]
.LVL10997:
.LBB22290:
.LBI22276:
.LBB22284:
.LBB22278:
.LBI22278:
.LBB22279:
	ldr	r1, .L11031+16
.LBE22279:
.LBE22278:
.LBE22284:
.LBE22290:
	ldrsb	ip, [ip, #1]
.LBB22291:
.LBB22285:
.LBB22281:
.LBB22280:
	strb	r4, [r1, r3]
.LVL10998:
.LBE22280:
.LBE22281:
.LBE22285:
.LBE22291:
	mov	r0, #0
.LBB22292:
.LBB22286:
	add	r3, r2, r3, lsl #4
.LVL10999:
.LBE22286:
.LBE22292:
.LBB22293:
.LBB22294:
.LBB22295:
.LBB22296:
	strb	r4, [r1, ip]
.LBE22296:
.LBE22295:
	add	ip, r2, ip, lsl #4
.LBE22294:
.LBE22293:
	mov	r1, r6
.LBB22300:
.LBB22287:
	vstr.32	s14, [r3, #4]
	vstr.32	s13, [r3]
	str	lr, [r3, #12]	@ float
	str	lr, [r3, #8]	@ float
.LVL11000:
.LBE22287:
.LBE22300:
.LBB22301:
.LBI22293:
.LBB22299:
.LBB22298:
.LBI22295:
.LBB22297:
.LBE22297:
.LBE22298:
	vstr.32	s15, [ip, #4]
	vstr.32	s13, [ip]
	str	lr, [ip, #12]	@ float
	str	lr, [ip, #8]	@ float
.LVL11001:
.LBE22299:
.LBE22301:
	bl	C3D_TexBind
.LVL11002:
	mov	r1, r6
	mov	r0, r4
	bl	C3D_TexBind
.LVL11003:
	mov	r1, r6
	mov	r0, #2
	bl	C3D_TexBind
.LVL11004:
	b	.L10765
.LVL11005:
.L11023:
.LBE22225:
.LBE22302:
.LBE22447:
.LBB22448:
.LBB22174:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL11006:
	b	.L10748
.LVL11007:
.L11026:
.LBE22174:
.LBE22448:
.LBB22449:
.LBB22423:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL11008:
	b	.L10758
.LVL11009:
.L10816:
.LBE22423:
.LBE22449:
.LBB22450:
.LBB22118:
	mov	r1, #0
	b	.L10668
.LVL11010:
.L10696:
.LBB22113:
.LBB22108:
.LBB22102:
.LBB22095:
	ldr	r3, .L11031+92
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
	b	.L10694
.L11032:
	.align	2
.L11031:
	.word	0
	.word	983055
	.word	196612
	.word	65537
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	917571
	.word	__C3D_Context
	.word	131074
	.word	196835
	.word	65541
	.word	16711935
	.word	131076
	.word	983042
	.word	196611
	.word	6226015
	.word	logged_.6
	.word	.LC314
	.word	196836
	.word	-16776961
	.word	4069
	.word	-65536
	.word	4067
	.word	.LC309
.LBE22095:
.LBE22102:
.LBE22108:
.LBE22113:
.LBE22118:
.LBE22450:
.LFE442:
	.size	flushBatch, .-flushBatch
@@ dp ordinary
emitQuad:
.LVL16841:
.LFB481:
	@ args = 4, pretend = 0, frame = 0
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL16842:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL16843:
	sub	sp, sp, #8
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #48]
	beq	.L16369
.LVL16844:
.L16351:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L16353
	mov	r0, r5
.LVL16845:
	bl	transparentDrawIsNoop
.LVL16846:
	cmp	r0, #0
	bne	.L16350
.L16353:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L16354
	mov	r0, r5
	bl	recordingSurface
.LVL16847:
	cmp	r0, #0
	beq	.L16356
.LBB29798:
	ldr	r3, .L16373+12
	ldrb	r2, [r3, #2031]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16370
.LVL16848:
.L16350:
.LBE29798:
	add	sp, sp, #8
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL16849:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL16850:
.L16354:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL16851:
	cmp	r0, #0
	bne	.L16350
	mov	r0, r5
	bl	recordingSurface
.LVL16852:
	subs	r1, r0, #0
	beq	.L16356
	vldr.32	s3, .L16373
.LVL16853:
	mov	r3, r7
	mov	r0, r5
.LVL16854:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL16855:
	vmov.f32	s1, s3
.LVL16856:
	vmov.f32	s0, s3
.LVL16857:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL16858:
	b	.L16350
.LVL16859:
.L16356:
	vldr.32	s15, .L16373+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L16371
.L16357:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL16860:
	mov	r2, #6
	bl	reserveBatch
.LVL16861:
	cmp	r0, #0
	beq	.L16350
	add	r5, r5, #12288
.LVL16862:
	ldr	r3, [r5, #584]	@ float
.LVL16863:
	ldr	ip, [r7]	@ float
	ldr	r2, [r6]	@ float
.LVL16864:
	ldr	r1, [r4]	@ unaligned
.LVL16865:
.LBB29799:
.LBI29799:
.LBB29800:
	vstr.32	s18, [r0, #12]
.LVL16866:
	vstr.32	s16, [r0, #16]
	str	r1, [r0, #20]
	str	ip, [r0]	@ float
	str	r2, [r0, #4]	@ float
	str	r3, [r0, #8]	@ float
.LVL16867:
.LBE29800:
.LBE29799:
	ldr	ip, [r7, #4]	@ float
	ldr	r2, [r6, #4]	@ float
.LVL16868:
	ldr	lr, [r4, #4]	@ unaligned
.LVL16869:
.LBB29801:
.LBI29801:
.LBB29802:
	vstr.32	s19, [r0, #36]
.LVL16870:
	vstr.32	s16, [r0, #40]
	str	lr, [r0, #44]
	str	r3, [r0, #32]	@ float
	str	ip, [r0, #24]	@ float
	str	r2, [r0, #28]	@ float
.LVL16871:
.LBE29802:
.LBE29801:
	ldr	ip, [r6, #8]	@ float
.LVL16872:
	ldr	lr, [r7, #8]	@ float
.LVL16873:
	ldr	r2, [r4, #8]	@ unaligned
.LVL16874:
.LBB29803:
.LBI29803:
.LBB29804:
	vstr.32	s19, [r0, #60]
.LVL16875:
	vstr.32	s17, [r0, #64]
	str	r2, [r0, #68]
.LBE29804:
.LBE29803:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL16876:
.LBB29806:
.LBB29805:
	str	r3, [r0, #56]	@ float
	str	lr, [r0, #48]	@ float
	str	ip, [r0, #52]	@ float
.LVL16877:
.LBE29805:
.LBE29806:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L16372
	ldr	lr, [r6]	@ float
.LVL16878:
	ldr	r4, [r7]	@ float
.LVL16879:
.LBB29807:
.LBI29807:
.LBB29808:
	vstr.32	s18, [r0, #84]
	vstr.32	s16, [r0, #88]
	str	r1, [r0, #92]
	str	r3, [r0, #80]	@ float
	str	r4, [r0, #72]	@ float
	str	lr, [r0, #76]	@ float
.LVL16880:
.LBE29808:
.LBE29807:
	ldr	r1, [r6, #8]	@ float
.LVL16881:
	ldr	lr, [r7, #8]	@ float
.LVL16882:
.LBB29809:
.LBI29809:
.LBB29810:
	vstr.32	s19, [r0, #108]
	vstr.32	s17, [r0, #112]
	str	r2, [r0, #116]
	str	r3, [r0, #104]	@ float
	str	lr, [r0, #96]	@ float
	str	r1, [r0, #100]	@ float
.LVL16883:
.LBE29810:
.LBE29809:
	ldr	r1, [r7, #12]	@ float
	ldr	r2, [r6, #12]	@ float
.LVL16884:
.LBB29811:
.LBI29811:
.LBB29812:
	vstr.32	s18, [r0, #132]
.LVL16885:
	vstr.32	s17, [r0, #136]
	str	r3, [r0, #128]	@ float
	str	ip, [r0, #140]
	str	r1, [r0, #120]	@ float
	str	r2, [r0, #124]	@ float
.LVL16886:
.LBE29812:
.LBE29811:
	add	sp, sp, #8
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL16887:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL16888:
.L16369:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L16351
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L16351
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL16889:
	cmp	r1, #0
	bne	.L16351
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL16890:
	b	.L16350
.LVL16891:
.L16371:
	vldr.32	s15, .L16373+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L16357
.LVL16892:
.L16372:
	ldr	r1, [r7, #12]	@ float
	ldr	r2, [r6, #12]	@ float
.LVL16893:
.LBB29813:
.LBI29813:
.LBB29814:
	vstr.32	s18, [r0, #84]
.LVL16894:
	vstr.32	s17, [r0, #88]
	str	r3, [r0, #80]	@ float
	str	ip, [r0, #92]
	str	r1, [r0, #72]	@ float
	str	r2, [r0, #76]	@ float
.LVL16895:
.LBE29814:
.LBE29813:
	b	.L16350
.LVL16896:
.L16370:
.LBB29815:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L16373+16
.LVL16897:
	strb	r2, [r3, #2031]
.LBE29815:
	add	sp, sp, #8
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL16898:
.LBB29816:
	b	logWarn
.LVL16899:
.L16374:
	.align	2
.L16373:
	.word	0
	.word	981467136
	.word	1065353216
	.word	.LANCHOR11
	.word	.LC439
.LBE29816:
.LFE481:
	.size	emitQuad, .-emitQuad
flushBatch:
.LVL9782:
.LFB437:
	@ args = 0, pretend = 0, frame = 368
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11}
	add	fp, r0, #12288
	ldr	r3, [fp, #3608]
	sub	sp, sp, #436
	str	r3, [sp, #104]
	ldrb	r3, [fp, #3832]	@ zero_extendqisi2
	mov	r10, r0
	cmp	r3, #0
	ldr	r5, [fp, #3604]
	ldr	r7, [fp, #3644]
	bne	.L9877
.LVL9783:
.L9515:
	ldr	r3, [sp, #104]
	subs	r3, r5, r3
.LVL9784:
	str	r3, [sp, #64]
	beq	.L9545
	cmp	r7, #0
	beq	.L9545
	add	r2, r10, #28672
	ldrb	r3, [r2, #936]	@ zero_extendqisi2
.LVL9785:
	str	r2, [sp, #100]
	cmp	r3, #0
	beq	.L9548
	add	r8, r10, #20480
	ldr	r2, [r2, #932]
	ldr	r3, [r8, #348]
	cmp	r2, r3
	beq	.L9878
.L9548:
	ldr	r3, .L9912+12
	ldr	r3, [r3]
	cmp	r3, #0
	beq	.L9584
	ldr	r4, .L9912+16
	ldr	r5, .L9912+20
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	add	r9, r10, #16384
	bls	.L9585
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9586
.L9584:
.LBB20991:
	ldr	r3, .L9912+44
	ldrb	r2, [r3, #-1105]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L9879
.L9587:
.LBE20991:
.LBB20992:
.LBB20993:
	mov	r2, #0
	mov	r3, #1
.LBE20993:
.LBE20992:
	ldr	r1, [fp, #3604]
.LBB20996:
.LBB20994:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
.LBE20994:
.LBE20996:
	str	r1, [fp, #3608]
.LVL9786:
.LBB20997:
.LBI20992:
.LBB20995:
	ldr	r1, [fp, #3644]
	cmp	r0, r2
	str	r1, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
.LBE20995:
.LBE20997:
.LBB20998:
.LBB20999:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
.LVL9787:
.L9514:
.LBE20999:
.LBE20998:
	add	sp, sp, #436
	@ sp needed
	vldm	sp!, {d8-d11}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL9788:
.L9586:
.LBB21003:
.LBI21003:
.LBB21004:
.LBB21005:
.LBI21005:
.LBB21006:
	add	r3, r10, #20480
	ldr	r1, [r3, #356]
	ldr	r2, [r3, #348]
	cmp	r1, r2
.LVL9789:
	ldreq	r6, [r3, #352]
	movne	r6, #9
	addeq	r6, r6, #9
	bl	CtrGpu_queueCapacity
.LVL9790:
.LBE21006:
.LBE21005:
	cmp	r0, r6
	bcs	.L9880
.L9590:
.LBB21007:
	ldr	r3, .L9912+44
	ldrb	r2, [r3, #-1104]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L9881
.L9594:
.LBE21007:
.LVL9791:
.LBB21008:
.LBI21008:
.LBB21009:
	mov	r0, r10
	add	r1, sp, #272
	bl	endFrameEarly
.LVL9792:
	mov	r0, r10
	add	r1, sp, #272
	bl	resumeFrame
.LVL9793:
.L9585:
.LBE21009:
.LBE21008:
.LBE21004:
.LBE21003:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	CtrDrawpath_batch
.LVL9794:
	cmp	r0, #0
	bne	.L9595
	ldr	r3, [sp, #100]
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9882
	add	r8, r10, #20480
	ldrb	r3, [r8, #2320]	@ zero_extendqisi2
	sub	r2, r3, #1
	cmp	r3, #4
	cmpne	r2, #1
	bls	.L9883
	mov	r0, r10
	bl	prophecyBatches
.LVL9795:
	cmp	r0, #0
	bne	.L9884
	ldrb	r3, [r8, #1639]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9885
	ldrb	r3, [r8, #2160]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9886
	ldrb	r4, [r8, #2280]	@ zero_extendqisi2
	cmp	r4, #0
	bne	.L9887
	ldrb	r5, [r8, #2401]	@ zero_extendqisi2
	cmp	r5, #0
	bne	.L9888
	ldr	r3, [fp, #3660]
	cmp	r3, #1
	bhi	.L9889
	ldr	r3, [sp, #100]
.LBB21019:
.LBB21020:
	ldr	r7, [fp, #3644]
.LBE21020:
.LBE21019:
	ldr	r3, [r3, #564]
	str	r3, [sp, #72]
	cmp	r3, #0
.LBB21294:
.LBB21295:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBE21295:
.LBE21294:
	beq	.L9655
.LVL9796:
.LBB21471:
.LBI21471:
.LBB21472:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB21473:
.LBB21474:
	ldr	r2, [r7, #12]
.LBE21474:
.LBE21473:
	lsrne	r3, r3, #5
.LVL9797:
.LBB21477:
.LBI21473:
.LBB21475:
	rsb	r3, r3, #0
.LVL9798:
	and	r3, r3, #6
.LVL9799:
	bic	r2, r2, #6
	orr	r2, r2, r3
.LBE21475:
.LBE21477:
.LBB21478:
.LBB21479:
	ldr	r1, [sp, #72]
.LBE21479:
.LBE21478:
.LBB21481:
.LBB21476:
	str	r2, [r7, #12]
.LVL9800:
.LBE21476:
.LBE21481:
.LBB21482:
.LBI21478:
.LBB21480:
	ldr	r2, [r1, #12]
	add	r4, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	add	r6, r10, #16000
	str	r5, [sp, #80]
	add	r5, r10, #16064
	str	r4, [sp, #68]
	str	r4, [sp, #76]
	str	r3, [r1, #12]
.LVL9801:
.LBE21480:
.LBE21482:
.LBB21483:
	add	r6, r6, #60
	add	r5, r5, #12
.LVL9802:
.L9658:
	mov	ip, r4
	ldr	lr, [r6, #4]!
	add	r4, r4, #20
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
	cmp	r6, r5
	str	r3, [ip]
	bne	.L9658
.LBE21483:
.LBB21484:
.LBB21485:
	mov	r3, #0
	str	r3, [sp, #288]
	mov	r3, #512
.LBE21485:
.LBE21484:
	add	r4, r10, #24576
.LBB21489:
.LBB21486:
	str	r3, [sp, #276]
.LBE21486:
.LBE21489:
	ldrb	r3, [r4, #1464]	@ zero_extendqisi2
.LBB21490:
.LBB21491:
	mov	r2, #4
.LBE21491:
.LBE21490:
	cmp	r3, #2
.LBB21494:
.LBB21495:
	ldr	r3, .L9912+24
	add	r1, sp, #272
	strh	r3, [r1]	@ movhi
.LBE21495:
.LBE21494:
.LBB21497:
.LBB21498:
	movne	r3, #3
.LBE21498:
.LBE21497:
.LBB21499:
.LBB21500:
	addeq	r1, sp, #280
	addeq	r1, r1, #2
.LBE21500:
.LBE21499:
.LBB21503:
.LBB21492:
	str	r2, [sp, #280]
.LBE21492:
.LBE21503:
.LBB21504:
.LBB21501:
	strheq	r2, [r1]	@ movhi
	add	r2, sp, #272
	strh	r3, [r2, #2]	@ movhi
.LBE21501:
.LBE21504:
.LBB21505:
.LBB21506:
	ldrb	r3, [r4, #1477]	@ zero_extendqisi2
	add	r2, r2, #2
	cmp	r3, #0
.LBE21506:
.LBE21505:
.LBB21531:
.LBB21487:
	ldr	r5, [sp, #80]
.LBE21487:
.LBE21531:
.LVL9803:
.LBB21532:
.LBI21484:
.LBB21488:
.LBE21488:
.LBE21532:
.LBB21533:
.LBI21494:
.LBB21496:
.LBE21496:
.LBE21533:
.LBB21534:
.LBI21490:
.LBB21493:
.LBE21493:
.LBE21534:
.LBB21535:
.LBI21535:
.LBB21536:
.LBE21536:
.LBE21535:
.LBB21537:
.LBI21499:
.LBB21502:
.LBE21502:
.LBE21537:
.LBB21538:
.LBI21505:
.LBB21529:
	beq	.L9660
	mov	r0, r10
	bl	palWeightNow
.LVL9804:
	mov	r3, #0
	ldr	r1, [r4, #1468]
	add	r2, r4, #1472
	cmp	r1, #255
	vstr.32	s0, [r2, #8]
	vmov.f32	s15, s0
	strb	r3, [r4, #1477]
	bhi	.L9660
.LBB21507:
.LVL9805:
.LBB21508:
.LBI21508:
.LBB21509:
	vcmp.f32	s0, #0
.LBE21509:
.LBE21508:
	mov	r3, #12
.LBB21523:
.LBB21518:
	vmrs	APSR_nzcv, FPSCR
.LBE21518:
.LBE21523:
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldrb	r3, [r3, #204]	@ zero_extendqisi2
.LBB21524:
.LBB21519:
	bls	.L9862
.LVL9806:
.LBB21510:
.LBI21510:
.LBB21511:
	vldr.32	s14, .L9912
	vcmp.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L9863
	vldr.32	s13, .L9912+4
	vldr.32	s14, .L9912+8
	vmla.f32	s14, s0, s13
	vcvt.u32.f32	s14, s14
	vstr.32	s14, [sp, #80]	@ int
	ldrb	r5, [sp, #80]	@ zero_extendqisi2
.LVL9807:
.LBE21511:
.LBE21510:
.LBE21519:
.LBE21524:
	cmp	r5, r3
	beq	.L9665
.LVL9808:
.L9693:
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldr	r0, [r3, #208]
	ldr	r2, [r8, #348]
	add	r0, r0, #30
	cmp	r0, r2
	addhi	r0, r2, #60
	strhi	r0, [r3, #212]
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	str	r2, [r3, #208]
	strb	r5, [r3, #204]
.L9660:
.LBE21507:
	add	r4, r4, #1472
	vldr.32	s15, [r4, #8]
.LVL9809:
.LBE21529:
.LBE21538:
.LBB21539:
.LBI21539:
.LBB21540:
	vcmp.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	bls	.L9667
.LVL9810:
.LBB21541:
.LBI21541:
.LBB21542:
	vldr.32	s14, .L9912
	vcmp.f32	s15, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L9669
.LVL9811:
.L9665:
	vldr.32	s13, .L9912+4
	vldr.32	s14, .L9912+8
	vmla.f32	s14, s15, s13
.LBE21542:
.LBE21541:
.LBE21540:
.LBE21539:
	vcvt.u32.f32	s15, s14
.LVL9812:
	vmov	r3, s15	@ int
	lsl	r3, r3, #24
.LVL9813:
.L9694:
.LBB21543:
.LBI21543:
.LBB21544:
.LBE21544:
.LBE21543:
	ldr	r8, [sp, #68]
	add	r6, sp, #292
.LBB21546:
.LBB21545:
	str	r3, [sp, #284]
.LVL9814:
.LBE21545:
.LBE21546:
	ldmia	r8!, {r0, r1, r2, r3}
	stmia	r6!, {r0, r1, r2, r3}
	ldr	r3, [r8]
	add	r4, sp, #312
	str	r3, [r6]
.LVL9815:
.LBB21547:
.LBI21547:
.LBB21548:
	ldr	r3, .L9912+108
.LBE21548:
.LBE21547:
	add	r5, sp, #172
.LBB21550:
.LBB21549:
	str	r3, [sp, #292]
.LVL9816:
.LBE21549:
.LBE21550:
	ldmia	r5!, {r0, r1, r2, r3}
	stmia	r4!, {r0, r1, r2, r3}
	ldr	r3, [r5]
	add	ip, sp, #332
	add	lr, sp, #192
	str	r3, [r4]
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
.LBB21551:
.LBB21552:
.LBB21553:
.LBB21554:
	mov	r4, #1
.LBE21554:
.LBE21553:
.LBE21552:
.LBE21551:
	str	r3, [ip]
	ldr	r5, [sp, #100]
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL9817:
	mov	r3, r5
	ldr	lr, [r3, #580]	@ float
.LVL9818:
	add	r3, r3, #540
	ldrsb	r3, [r3]
.LVL9819:
.LBB21562:
.LBB21559:
	ldr	r2, .L9912+128
.LBB21557:
.LBB21555:
	ldr	ip, .L9912+124
.LBE21555:
.LBE21557:
.LBE21559:
.LBE21562:
	mov	r1, r7
	ldr	r6, [r5, #572]	@ float
	ldr	r7, [r5, #568]	@ float
.LVL9820:
	ldr	r5, [r5, #576]	@ float
.LVL9821:
.LBB21563:
.LBI21551:
.LBB21560:
.LBB21558:
.LBI21553:
.LBB21556:
	strb	r4, [ip, r3]
.LVL9822:
.LBE21556:
.LBE21558:
.LBE21560:
.LBE21563:
	mov	r0, #0
.LBB21564:
.LBB21561:
	add	r3, r2, r3, lsl #4
.LVL9823:
	str	r5, [r3, #4]	@ float
	str	r7, [r3, #12]	@ float
	str	r6, [r3, #8]	@ float
	str	lr, [r3]	@ float
.LVL9824:
.LBE21561:
.LBE21564:
	bl	C3D_TexBind
.LVL9825:
	mov	r0, r4
	ldr	r1, [sp, #72]
	bl	C3D_TexBind
.LVL9826:
.LBB21565:
	mov	r4, #0
	add	r5, sp, #272
.LVL9827:
.L9671:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9828:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9829:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL9830:
	bne	.L9671
.LBE21565:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9672
.LVL9831:
.LBB21566:
.LBI21566:
.LBB21567:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9672
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L9890
.LVL9832:
.L9672:
.LBE21567:
.LBE21566:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL9833:
.L9673:
.LBB21568:
	mov	r4, #0
.LVL9834:
	ldr	r5, [sp, #76]
.LVL9835:
.L9674:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9836:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9837:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL9838:
	bne	.L9674
.LVL9839:
.L9875:
.LBE21568:
	mov	r4, #0
	ldr	r3, .L9912+60
	ldr	r0, [fp, #3768]
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
	bl	C3D_BindProgram
.LVL9840:
	strb	r4, [r9, #3209]
.L9595:
.LBE21472:
.LBE21471:
	mov	r2, #1
	ldr	r3, [r9, #3512]
	strb	r2, [r9, #3540]
	cmp	r3, #0
	ldrge	r1, [r9, #3420]
	addge	r3, r3, r3, lsl #5
	addge	r3, r1, r3, lsl #3
	strb	r2, [r9, #3552]
	strbge	r2, [r3, #41]
.LBB21571:
.LBB21572:
	mov	r2, #1
	mov	r1, #0
.LBE21572:
.LBE21571:
	ldr	r3, [fp, #3604]
	ldr	r0, [sp, #100]
	str	r3, [fp, #3608]
	ldr	r3, [r0, #784]
	add	r3, r3, r2
	str	r3, [r0, #784]
.LVL9841:
.LBB21574:
.LBI21571:
.LBB21573:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
	ldr	r3, [fp, #3644]
	cmp	r0, r1
	str	r3, [fp, #3648]
	str	r2, [fp, #3660]
	strb	r2, [fp, #3664]
	strb	r1, [fp, #3772]
.LBE21573:
.LBE21574:
.LBB21575:
.LBB21000:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L9514
.LVL9842:
.L9545:
.LBE21000:
.LBE21575:
.LBB21576:
.LBB21001:
	mov	r2, #0
	mov	r3, #1
.LVL9843:
	ldrb	r1, [fp, #3630]	@ zero_extendqisi2
.LBE21001:
.LBE21576:
	str	r5, [fp, #3608]
.LVL9844:
.LBB21577:
.LBI20998:
.LBB21002:
	cmp	r1, r2
	str	r7, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L9514
.LVL9845:
.L9877:
.LBE21002:
.LBE21577:
.LBB21578:
.LBI21578:
.LBB21579:
	mov	ip, #0
	add	r2, fp, #3616
	strb	ip, [fp, #3832]
.LVL9846:
	ldrh	r2, [r2, #13]	@ unaligned
	add	r1, r0, #15936
	str	r2, [sp, #128]
	mov	r2, r1
	add	lr, r0, #28672
	ldr	r0, [fp, #3660]
.LVL9847:
	ldr	r2, [r2, #8]	@ unaligned
	str	r0, [sp, #108]
.LVL9848:
	ldrb	r0, [fp, #3664]	@ zero_extendqisi2
	str	r1, [sp, #116]
	str	r0, [sp, #120]
	ldrb	r0, [fp, #3772]	@ zero_extendqisi2
	add	r3, sp, #272
	str	r0, [sp, #124]
	ldr	r0, [r1]	@ unaligned
	ldr	r1, [r1, #4]	@ unaligned
	ldr	r4, [fp, #3836]
	ldr	r6, [fp, #3840]
	str	r3, [sp, #132]
	stmia	r3!, {r0, r1, r2}
.LVL9849:
	ldr	r3, [lr, #564]
	cmp	r4, #1
	str	lr, [sp, #100]
	str	r6, [sp, #96]
	str	r3, [sp, #112]
.LVL9850:
	bls	.L9516
.LBB21580:
.LVL9851:
	cmp	r6, ip
	beq	.L9518
	add	r8, r10, #16192
	add	r8, r8, #8
.LVL9852:
	str	r7, [sp, #80]
.LBB21581:
.LBB21582:
	mov	r6, ip
	mov	r7, r8
	mov	r9, r5
	add	r3, r10, #19200
.LVL9853:
	str	r3, [sp, #88]
	ldrb	r2, [r8, #16]	@ zero_extendqisi2
.LBB21583:
.LBB21584:
	add	r3, r10, #16384
.LBE21584:
.LBE21583:
.LBE21582:
.LBE21581:
	str	ip, [sp, #84]
.LBB21607:
.LBB21604:
.LBB21599:
.LBB21594:
	str	r3, [sp, #92]
	str	r4, [sp, #76]
.LVL9854:
.L9519:
.LBE21594:
.LBE21599:
	cmp	r2, r6
	bls	.L9891
.L9536:
	ldr	r0, [r8, #4]!
.LVL9855:
.LBB21600:
.LBI21583:
.LBB21595:
	ldrb	r1, [r0, #4]	@ zero_extendqisi2
	and	r1, r1, #15
.LVL9856:
	add	r3, r1, #15
	and	r3, r3, #15
	cmp	r3, #2
	bls	.L9873
	cmp	r1, #12
	beq	.L9873
	ands	r3, r1, #11
	bne	.L9869
	ldr	r5, [r0]
	cmp	r5, #0
	beq	.L9869
.LBE21595:
.LBE21600:
	ldr	ip, [fp, #3852]
.LBB21601:
.LBB21596:
	ldr	lr, [ip, #20]
	ldr	r2, [ip, #24]
	mul	lr, r2, lr
.LVL9857:
.LBB21585:
	cmp	lr, #0
	ble	.L9869
	ldr	r2, [ip, #28]
	b	.L9525
.L9913:
	.align	2
.L9912:
	.word	1065353216
	.word	1132396544
	.word	1056964608
	.word	gpuCmdBuf
	.word	gpuCmdBufOffset
	.word	gpuCmdBufSize
	.word	3651
	.word	-1030792151
	.word	.LC272
	.word	.LC280
	.word	.LC276
	.word	.LANCHOR11
	.word	.LC271
	.word	921140
	.word	3892
	.word	__C3D_Context
	.word	921155
	.word	983295
	.word	-8355712
	.word	.LC267
	.word	.LC274
	.word	.LC279
	.word	.LC265
	.word	.LC266
	.word	.LC273
	.word	.LC278
	.word	.LC281
	.word	983055
	.word	196611
	.word	6227188
	.word	65540
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	-831624408
	.word	1315859240
	.word	.LC81
	.word	.LC268
	.word	.LC269
	.word	.LC270
	.word	.LC275
	.word	65537
	.word	5505108
	.word	15663343
.LVL9858:
.L9892:
	add	r3, r3, #1
.LVL9859:
	cmp	lr, r3
	add	r2, r2, #60
	beq	.L9869
.LVL9860:
.L9525:
	cmp	r0, r2
	bne	.L9892
.LBE21585:
.LVL9861:
	ldr	r2, [r10, #736]
.LBB21586:
	mov	r4, #0
.LBE21586:
	sub	r2, ip, r2
	ldr	ip, .L9912+28
	asr	r2, r2, #2
	mul	r2, ip, r2
.LVL9862:
.LBB21589:
	ldrh	ip, [r0, #8]
	ldrh	lr, [r0, #10]
.LVL9863:
	str	ip, [sp, #64]
	ldr	ip, [sp, #88]
	str	r0, [sp, #68]
	add	ip, ip, #68
	str	r5, [sp, #72]
	b	.L9528
.LVL9864:
.L9526:
	add	r4, r4, #1
.LVL9865:
	cmp	r4, #16
	add	ip, ip, #20
	beq	.L9893
.LVL9866:
.L9528:
.LBB21587:
.LBE21587:
.LBB21588:
	ldr	r0, [ip]
	cmp	r2, r0
	bne	.L9526
	ldr	r0, [ip, #4]
	cmp	r0, r3
	bne	.L9526
	ldr	r0, [ip, #8]
	cmp	r0, r1
	bne	.L9526
	ldrh	r0, [ip, #12]
	cmp	r0, lr
	bne	.L9526
	ldrh	r0, [ip, #14]
	ldr	r5, [sp, #64]
	cmp	r0, r5
	bne	.L9526
.LVL9867:
	add	r3, r4, r4, lsl #2
.LVL9868:
	add	r3, r10, r3, lsl #2
	add	r3, r3, #19200
	ldrb	ip, [r3, #84]	@ zero_extendqisi2
	b	.L9527
.LVL9869:
.L9869:
.LBE21588:
.LBE21589:
.LBE21596:
.LBE21601:
.LBE21604:
.LBE21607:
.LBE21580:
.LBB21610:
	ldr	r3, .L9912+44
	mov	r5, r9
	ldrb	r2, [r3, #-1106]	@ zero_extendqisi2
	ldr	r4, [sp, #76]
	cmp	r2, #0
	ldr	r7, [sp, #80]
.LBE21610:
.LBB21611:
	bne	.L9518
	mov	r2, #1
	mov	r1, r4
	ldr	r0, .L9912+32
	strb	r2, [r3, #-1106]
	bl	logWarn
.LVL9870:
.LBE21611:
	ldr	r3, [fp, #3840]
.LBB21612:
	ldr	r4, [fp, #3836]
.LBE21612:
	str	r3, [sp, #96]
.L9516:
.LBB21613:
.LVL9871:
	cmp	r4, #0
	beq	.L9543
.LVL9872:
.L9518:
	mov	r4, #0
	ldr	r2, [sp, #96]
.L9544:
.LVL9873:
	mov	r1, #0
	mov	r0, r10
	bl	addHoldDraw
.LVL9874:
	ldr	r3, [fp, #3836]
	add	r4, r4, #1
.LVL9875:
	cmp	r4, r3
.LBE21613:
	ldr	r2, [fp, #3840]
.LBB21614:
	bcc	.L9544
	str	r2, [sp, #96]
.LVL9876:
.L9543:
.LBE21614:
	mov	r0, r10
	ldr	r1, [sp, #96]
	ldr	r2, [fp, #3844]
	bl	addHoldDraw
.LVL9877:
	mov	r2, #0
	str	r2, [fp, #3836]
	str	r2, [fp, #3840]
	str	r2, [fp, #3844]
	ldr	r2, [sp, #104]
	ldr	r1, [sp, #112]
	str	r2, [fp, #3608]
	ldr	r2, [sp, #100]
	ldr	r3, [sp, #132]
	str	r5, [fp, #3604]
	str	r7, [fp, #3644]
	str	r1, [r2, #564]
	ldmia	r3!, {r0, r1, r2}
	ldr	r3, [sp, #116]
	add	ip, fp, #3616
	str	r0, [r3]	@ unaligned
	str	r1, [r3, #4]	@ unaligned
	str	r2, [r3, #8]	@ unaligned
	ldr	r3, [sp, #108]
	str	r3, [fp, #3660]
	ldr	r3, [sp, #120]
	strb	r3, [fp, #3664]
	ldr	r3, [sp, #124]
	strb	r3, [fp, #3772]
	ldr	r3, [sp, #128]
	strh	r3, [ip, #13]	@ unaligned
.LVL9878:
	b	.L9515
.LVL9879:
.L9879:
.LBE21579:
.LBE21578:
.LBB21633:
	mov	r2, #1
	ldr	r0, .L9912+36
	strb	r2, [r3, #-1105]
	bl	logWarn
.LVL9880:
	b	.L9587
.L9878:
.LBE21633:
.LBB21634:
.LBB21635:
	vldr.32	s13, .L9912+132
	vldr.32	s12, .L9912+136
	vmov.f32	s11, s13
	vmov.f32	s10, s12
	ldr	r3, [sp, #104]
	ldr	r2, [fp, #3600]
	add	r3, r3, r3, lsl #1
	add	r1, r5, r5, lsl #1
	add	r3, r2, r3, lsl #3
	add	r2, r2, r1, lsl #3
.L9549:
.LVL9881:
.LBB21636:
.LBB21637:
	vldr.32	s14, [r3]
.LVL9882:
	vcmpe.f32	s14, s10
	vldr.32	s15, [r3, #4]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s14
	vmovle.f32	s10, s14
.LVL9883:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s12
	vmovle.f32	s11, s14
.LVL9884:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s15
	vmovle.f32	s12, s15
.LVL9885:
	vmrs	APSR_nzcv, FPSCR
.LBE21637:
	add	r3, r3, #24
.LVL9886:
	vmovle.f32	s13, s15
.LVL9887:
	cmp	r2, r3
	bne	.L9549
.LVL9888:
.LBE21636:
.LBB21638:
	ldr	r3, [fp, #3660]
.LVL9889:
	cmp	r3, #0
	beq	.L9550
.LVL9890:
	ldr	r2, [fp, #3648]
	cmp	r3, #1
	str	r2, [sp, #136]
.LVL9891:
	beq	.L9699
.LVL9892:
	ldr	r2, [fp, #3652]
	cmp	r3, #2
	str	r2, [sp, #140]
.LVL9893:
	beq	.L9700
.LVL9894:
	ldr	r3, [fp, #3656]
	mov	r1, #2
	str	r3, [sp, #144]
.LVL9895:
	mov	r3, #3
.LVL9896:
.L9551:
.LBE21638:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	streq	r3, [sp, #76]
	beq	.L9554
	add	r1, r1, #2
	str	r1, [sp, #76]
.L9552:
.LVL9897:
	add	r3, sp, r3, lsl #2
.LVL9898:
	str	r2, [r3, #136]
.LBB21639:
.LVL9899:
.L9554:
.LBB21640:
	vcvt.f64.f32	d7, s10
	vmov.f64	d10, d7
	vcvt.f64.f32	d7, s11
	vmov.f64	d9, d7
	vcvt.f64.f32	d7, s12
	vmov.f64	d11, d7
	vcvt.f64.f32	d7, s13
.LBE21640:
	mov	r7, #0
.LBB21686:
	vmov.f64	d8, d7
.LBB21641:
.LBB21642:
	add	r3, r10, #15808
	add	r3, r3, #56
	str	r3, [sp, #80]
	add	r3, sp, #136
	str	r3, [sp, #72]
	add	r3, sp, #152
	add	r6, sp, #272
	add	r9, r10, #16384
	str	r3, [sp, #68]
	str	fp, [sp, #88]
.LVL9900:
.L9583:
.LBE21642:
.LBE21641:
	ldr	r3, [sp, #72]
	ldr	r4, [r3], #4
	str	r3, [sp, #72]
.LVL9901:
.LBB21679:
.LBI21641:
.LBB21672:
	ldr	r3, [sp, #80]
	cmp	r4, r3
	beq	.L9555
.LVL9902:
.LBB21643:
	ldr	ip, [r10, #740]
	cmp	ip, #0
	movne	r2, #0
	ldrne	r3, [r10, #736]
	beq	.L9557
.LVL9903:
.L9567:
.LBB21644:
	ldrb	r1, [r3]	@ zero_extendqisi2
	cmp	r1, #0
	beq	.L9559
	ldr	r5, [r3, #28]
	cmp	r5, #0
	beq	.L9559
.LVL9904:
.LBB21645:
	ldr	lr, [r3, #20]
	ldr	r1, [r3, #24]
	mul	lr, r1, lr
	cmp	lr, #0
	movgt	r0, #0
	ble	.L9559
.LVL9905:
.L9563:
.LBB21646:
.LBE21646:
.LBB21647:
	cmp	r4, r5
	ldr	r1, [r5, #52]
	beq	.L9561
	cmp	r4, r1
	beq	.L9703
.LBE21647:
	add	r0, r0, #1
.LVL9906:
	cmp	r0, lr
	add	r5, r5, #60
.LVL9907:
	bne	.L9563
.LVL9908:
.L9559:
.LBE21645:
.LBE21644:
	add	r2, r2, #1
.LVL9909:
	cmp	r2, ip
	add	r3, r3, #100
.LVL9910:
	bne	.L9567
.LVL9911:
.L9557:
.LBE21643:
.LBB21654:
	ldr	r3, [sp, #100]
	ldr	r3, [r3, #464]
	cmp	r3, #0
	beq	.L9568
	mov	r2, #0
	ldr	r1, [r3, #-16]
	sub	r3, r3, #4
.LBB21655:
.LBB21656:
.LVL9912:
.LBE21656:
.LBE21655:
	cmp	r1, r2
	ble	.L9568
.L9575:
.LBB21662:
	ldr	r5, [r3, #4]!
.LVL9913:
.LBB21657:
	add	ip, r5, #28
	cmp	r4, ip
	add	r0, r5, #52
	beq	.L9706
.LVL9914:
.LBE21657:
.LBE21662:
.LBB21663:
.LBB21658:
	cmp	r4, r0
	beq	.L9894
.LBE21658:
.LBE21663:
	add	r2, r2, #1
.LVL9915:
.LBB21664:
.LBB21659:
.LBE21659:
.LBE21664:
	cmp	r1, r2
	bgt	.L9575
.LVL9916:
.L9568:
.LBE21654:
.LBB21667:
	ldr	r1, [r9, #3424]
	cmp	r1, #0
	beq	.L9579
	ldr	r2, [r9, #3420]
	mov	r3, #0
	add	r2, r2, #12
	b	.L9578
.LVL9917:
.L9576:
	add	r3, r3, #1
.LVL9918:
	cmp	r3, r1
	add	r2, r2, #264
	beq	.L9579
.LVL9919:
.L9578:
	cmp	r4, r2
	bne	.L9576
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L9912+40
	bl	snprintf
.LVL9920:
.L9577:
.LBE21667:
.LBE21672:
.LBE21679:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL9921:
	mov	r2, #40
	mov	r5, r0
.LVL9922:
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL9923:
	bl	memset
.LVL9924:
	b	.L9558
.LVL9925:
.L9873:
.LBE21686:
.LBE21639:
.LBE21635:
.LBE21634:
.LBB21702:
.LBB21632:
.LBB21615:
.LBB21608:
.LBB21605:
	add	r6, r6, #1
.LVL9926:
	cmp	r2, r6
	bhi	.L9536
.L9891:
.LBE21605:
.LBE21608:
	ldr	r3, [sp, #84]
	ldr	r2, [sp, #96]
	add	r3, r3, #1
	cmp	r3, r2
	str	r3, [sp, #84]
.LVL9927:
	beq	.L9537
	add	r7, r7, #24
	mov	r8, r7
.LBB21609:
.LBB21606:
	mov	r6, #0
.LVL9928:
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	b	.L9519
.LVL9929:
.L9893:
.LBB21602:
.LBB21597:
	ldr	ip, [sp, #64]
	cmp	r1, #0
	mul	lr, ip, lr
	ldr	r0, [sp, #68]
	ldr	r5, [sp, #72]
.LVL9930:
	beq	.L9529
.LVL9931:
.LBB21590:
.LBB21591:
	cmp	lr, #0
	movne	r4, #0
.LVL9932:
	subne	r5, r5, #2
	strne	r8, [sp, #64]
	beq	.L9531
.LVL9933:
.L9535:
	ldrh	ip, [r5, #2]!
	add	r4, r4, #1
.LVL9934:
	add	ip, ip, #1
	tst	ip, #14
	moveq	ip, #1
	movne	ip, #0
.LVL9935:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L9535
.LVL9936:
.L9872:
	ldr	r8, [sp, #64]
.LVL9937:
.L9533:
.LBE21591:
.LBE21590:
	ldr	r5, [sp, #92]
	ldr	lr, [r5, #3204]
.LVL9938:
	add	r4, lr, #1
	and	lr, lr, #15
.LVL9939:
	add	lr, lr, lr, lsl #2
.LVL9940:
	add	lr, r10, lr, lsl #2
	str	r4, [r5, #3204]
.LVL9941:
	add	lr, lr, #19200
	ldrh	r4, [r0, #10]
.LVL9942:
	ldrh	r0, [r0, #8]
	strd	r2, [lr, #68]
.LVL9943:
	str	r1, [lr, #76]
	strh	r4, [lr, #80]	@ movhi
	strh	r0, [lr, #82]	@ movhi
	strb	ip, [lr, #84]
.LVL9944:
.L9527:
.LBE21597:
.LBE21602:
	cmp	ip, #0
	beq	.L9869
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	add	r6, r6, #1
.LVL9945:
	b	.L9519
.LVL9946:
.L9529:
.LBB21603:
.LBB21598:
.LBB21592:
.LBB21593:
	cmp	lr, #0
	movne	r4, r1
.LVL9947:
	subne	r5, r5, #4
	strne	r8, [sp, #64]
	beq	.L9531
.LVL9948:
.L9534:
	ldr	ip, [r5, #4]!
	add	r4, r4, #1
.LVL9949:
	add	ip, ip, #1
	tst	ip, #254
	moveq	ip, #1
	movne	ip, #0
.LVL9950:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L9534
	b	.L9872
.LVL9951:
.L9531:
.LBE21593:
.LBE21592:
	mov	ip, #1
	b	.L9533
.LVL9952:
.L9537:
.LBE21598:
.LBE21603:
.LBE21606:
.LBE21609:
.LBE21615:
.LBB21616:
	ldr	r2, .L9912+44
	mov	r5, r9
	ldrb	r3, [r2, #-1107]	@ zero_extendqisi2
.LVL9953:
	ldr	r4, [sp, #76]
	cmp	r3, #0
	ldr	r7, [sp, #80]
.LBE21616:
.LVL9954:
.LBB21617:
	bne	.L9542
	b	.L9895
.LVL9955:
.L9896:
.LBE21617:
.LBB21618:
.LBB21619:
	bl	C3D_GetTexEnv
.LVL9956:
	mov	r3, #4
	mov	r2, #2
	mov	r6, r3
.LVL9957:
.L9540:
.LBB21620:
.LBI21620:
.LBB21621:
	strh	r2, [r0, #16]	@ movhi
.LVL9958:
.LBE21621:
.LBE21620:
	mov	r1, #0
	mov	r0, r10
	ldr	r2, [fp, #3840]
	strb	r3, [fp, #3833]
	bl	addHoldDraw
.LVL9959:
.LBE21619:
	subs	r4, r4, r6
.LVL9960:
	beq	.L9538
.LVL9961:
.L9542:
.LBB21626:
	cmp	r4, #3
	mov	r0, #0
	bhi	.L9896
.LVL9962:
	cmp	r4, #1
	beq	.L9897
	bl	C3D_GetTexEnv
.LVL9963:
	mov	r3, #2
	mov	r2, #1
	mov	r6, r3
	b	.L9540
.L9897:
.LVL9964:
	bl	C3D_GetTexEnv
.LVL9965:
.LBB21624:
.LBB21622:
	mov	r1, #0
.LBE21622:
.LBE21624:
	ldr	r2, [fp, #3840]
.LBB21625:
.LBB21623:
	strh	r1, [r0, #16]	@ movhi
.LVL9966:
.LBE21623:
.LBE21625:
	mov	r0, r10
	strb	r4, [fp, #3833]
	bl	addHoldDraw
.LVL9967:
.LBE21626:
.L9538:
.LBE21618:
	mov	r0, #0
	bl	C3D_GetTexEnv
.LVL9968:
.LBB21627:
.LBI21627:
.LBB21628:
	mov	r3, #0
	strh	r3, [r0, #16]	@ movhi
.LVL9969:
.LBE21628:
.LBE21627:
	mov	r3, #1
	strb	r3, [fp, #3833]
	ldr	r3, [fp, #3840]
	str	r3, [sp, #96]
	b	.L9543
.LVL9970:
.L9895:
.LBB21629:
	mov	r3, #1
	mov	r1, r4
	ldr	r0, .L9912+48
	strb	r3, [r2, #-1107]
	bl	logWarn
.LVL9971:
.LBE21629:
.LBB21630:
	ldr	r4, [fp, #3836]
.LBE21630:
.LBB21631:
.LVL9972:
	cmp	r4, #0
	bne	.L9542
	b	.L9538
.LVL9973:
.L9882:
.LBE21631:
.LBE21632:
.LBE21702:
.LBB21703:
.LBI21019:
.LBB21291:
	add	r8, sp, #272
.LBB21021:
	mov	r4, r0
.LBE21021:
	mov	r5, r8
.LBB21034:
.LBB21022:
.LBB21023:
	mov	r6, r0
.LBE21023:
.LBE21022:
.LBE21034:
	ldr	r2, [fp, #3644]
	add	r7, sp, #152
.LBB21035:
.LBB21036:
	ldr	r3, [r2, #12]
.LBE21036:
.LBE21035:
	str	r2, [sp, #72]
.LVL9974:
.LBB21038:
.LBI21035:
.LBB21037:
	bic	r3, r3, #6
	str	r3, [r2, #12]
.LVL9975:
.LBE21037:
.LBE21038:
	ldr	r3, [sp, #100]
.LBB21039:
.LBB21029:
.LBB21024:
	str	r7, [sp, #76]
.LBE21024:
.LBE21029:
.LBE21039:
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	str	r3, [sp, #68]
.LVL9976:
.LBB21040:
.L9597:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9977:
	mov	lr, r7
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r5, r5, #20
	str	r3, [lr]
.LBB21030:
.LBI21022:
.LBB21025:
	ldr	r3, .L9912+108
.LBE21025:
.LBE21030:
	add	r4, r4, #1
.LVL9978:
.LBB21031:
.LBB21026:
	str	r3, [r5, #-20]
	mvn	r3, #0
.LBE21026:
.LBE21031:
	cmp	r4, #6
.LBB21032:
.LBB21027:
	stmdb	r5, {r3, r6}
.LBE21027:
.LBE21032:
	add	r7, r7, #20
.LBB21033:
.LBB21028:
	str	r6, [r5, #-16]
	str	r6, [r5, #-12]
.LBE21028:
.LBE21033:
.LVL9979:
	bne	.L9597
.LBE21040:
	ldr	r3, [sp, #68]
	ldr	r7, [sp, #76]
	cmp	r3, #2
	beq	.L9898
.LVL9980:
.LBB21041:
.LBI21041:
.LBB21042:
.LBI21042:
.LBB21043:
.LBE21043:
.LBE21042:
.LBB21047:
.LBI21047:
.LBB21048:
.LBE21048:
.LBE21047:
.LBB21050:
.LBI21050:
.LBB21051:
.LBE21051:
.LBE21050:
.LBB21054:
.LBI21054:
.LBB21055:
.LBE21055:
.LBE21054:
.LBE21041:
.LBB21066:
.LBI21066:
.LBB21067:
.LBI21067:
.LBB21068:
.LBE21068:
.LBE21067:
.LBB21072:
.LBI21072:
.LBB21073:
.LBE21073:
.LBE21072:
.LBB21075:
.LBI21075:
.LBB21076:
.LBE21076:
.LBE21075:
.LBB21078:
.LBI21078:
.LBB21079:
.LBE21079:
.LBE21078:
.LBE21066:
.LBB21089:
.LBI21089:
.LBB21090:
.LBI21090:
.LBB21091:
.LBE21091:
.LBE21090:
.LBB21094:
.LBI21094:
.LBB21095:
.LBE21095:
.LBE21094:
.LBB21097:
.LBI21097:
.LBB21098:
.LBE21098:
.LBE21097:
.LBB21100:
.LBI21100:
.LBB21101:
.LBE21101:
.LBE21100:
.LBE21089:
.LBB21108:
.LBI21108:
.LBB21109:
.LBI21109:
.LBB21110:
.LBE21110:
.LBE21109:
.LBB21113:
.LBI21113:
.LBB21114:
.LBE21114:
.LBE21113:
.LBB21116:
.LBI21116:
.LBB21117:
.LBE21117:
.LBE21116:
.LBB21119:
.LBI21119:
.LBB21120:
.LBE21120:
.LBE21119:
.LBE21108:
.LBB21127:
.LBI21127:
.LBB21128:
.LBE21128:
.LBE21127:
.LBB21132:
.LBB21082:
.LBB21069:
	mvn	r3, #0
.LBE21069:
.LBE21082:
.LBE21132:
.LBB21133:
.LBB21058:
.LBB21044:
	mov	r1, #16
.LBE21044:
.LBE21058:
.LBE21133:
.LBB21134:
.LBB21129:
	mov	r0, #223
.LBE21129:
.LBE21134:
.LBB21135:
.LBB21083:
.LBB21070:
	str	r3, [sp, #304]
.LBE21070:
.LBE21083:
.LBE21135:
.LBB21136:
.LBB21122:
.LBB21111:
	str	r3, [sp, #344]
.LBE21111:
.LBE21122:
.LBE21136:
.LBB21137:
.LBB21059:
.LBB21052:
	mov	r2, #4
.LBE21052:
.LBE21059:
.LBE21137:
.LBB21138:
.LBB21084:
.LBB21080:
	mov	r3, #2
.LBE21080:
.LBE21084:
.LBE21138:
.LBB21139:
.LBB21130:
	add	ip, sp, #352
.LVL9981:
.LBE21130:
.LBE21139:
.LBB21140:
.LBB21060:
.LBB21045:
	str	r6, [sp, #288]
.LBE21045:
.LBE21060:
.LBE21140:
.LBB21141:
.LBB21085:
.LBB21071:
	str	r6, [sp, #296]
.LBE21071:
.LBE21085:
.LBB21086:
.LBB21077:
	str	r4, [sp, #300]
.LBE21077:
.LBE21086:
.LBE21141:
.LBB21142:
.LBB21123:
.LBB21118:
	str	r4, [sp, #340]
.LBE21118:
.LBE21123:
.LBE21142:
.LBB21143:
.LBB21103:
.LBB21092:
	str	r6, [sp, #328]
.LBE21092:
.LBE21103:
.LBE21143:
.LBB21144:
.LBB21124:
.LBB21112:
	str	r6, [sp, #336]
.LBE21112:
.LBE21124:
.LBE21144:
.LBB21145:
.LBB21131:
	strh	r0, [ip]	@ movhi
.LVL9982:
.LBE21131:
.LBE21145:
.LBB21146:
.LBI21146:
.LBB21147:
.LBE21147:
.LBE21146:
.LBB21149:
.LBB21061:
.LBB21046:
	str	r1, [sp, #276]
.LBE21046:
.LBE21061:
.LBE21149:
.LBB21150:
.LBB21104:
.LBB21093:
	str	r1, [sp, #316]
.LBE21093:
.LBE21104:
.LBE21150:
.LBB21151:
.LBB21152:
	add	r1, sp, #380
.LBE21152:
.LBE21151:
.LBB21155:
.LBB21062:
.LBB21053:
	str	r2, [sp, #280]
.LBE21053:
.LBE21062:
.LBE21155:
.LBB21156:
.LBB21087:
.LBB21081:
	str	r3, [sp, #308]
.LBE21081:
.LBE21087:
.LBE21156:
.LBB21157:
.LBB21105:
.LBB21099:
	str	r2, [sp, #320]
.LBE21099:
.LBE21105:
.LBE21157:
.LBB21158:
.LBB21153:
	strh	r2, [r1]	@ movhi
.LBE21153:
.LBE21158:
.LBB21159:
.LBB21160:
	add	r2, sp, #368
.LBE21160:
.LBE21159:
.LBB21163:
.LBB21125:
.LBB21121:
	str	r3, [sp, #348]
.LBE21121:
.LBE21125:
.LBE21163:
.LBB21164:
.LBB21161:
	strh	r3, [r2]	@ movhi
.LBE21161:
.LBE21164:
.LBB21165:
.LBB21148:
	mov	r3, #1
	add	r2, sp, #360
	strh	r3, [r2]	@ movhi
.LVL9983:
.LBE21148:
.LBE21165:
.LBB21166:
.LBI21159:
.LBB21162:
.LBE21162:
.LBE21166:
.LBB21167:
.LBI21167:
.LBB21168:
.LBE21168:
.LBE21167:
.LBB21171:
.LBB21063:
.LBB21056:
	ldr	r3, .L9912+72
.LBE21056:
.LBE21063:
.LBE21171:
.LBB21172:
.LBB21169:
	add	r2, sp, #372
.LVL9984:
.LBE21169:
.LBE21172:
.LBB21173:
.LBB21064:
.LBB21057:
	str	r3, [sp, #284]
.LBE21057:
.LBE21064:
.LBE21173:
.LBB21174:
.LBB21106:
.LBB21102:
	str	r3, [sp, #324]
.LBE21102:
.LBE21106:
.LBE21174:
.LBB21175:
.LBB21088:
.LBB21074:
	ldr	r3, .L9912+68
	str	r3, [sp, #292]
.LBE21074:
.LBE21088:
.LBE21175:
.LBB21176:
.LBB21126:
.LBB21115:
	str	r3, [sp, #332]
.LBE21115:
.LBE21126:
.LBE21176:
.LBB21177:
.LBB21065:
.LBB21049:
	ldr	r3, .L9912+52
	str	r3, [sp, #272]
.LBE21049:
.LBE21065:
.LBE21177:
.LBB21178:
.LBB21107:
.LBB21096:
	add	r3, r3, #32
	str	r3, [sp, #312]
.LBE21096:
.LBE21107:
.LBE21178:
.LBB21179:
.LBB21170:
	ldr	r3, .L9912+56
	strh	r3, [r2]	@ movhi
.LVL9985:
.LBE21170:
.LBE21179:
.LBB21180:
.LBI21151:
.LBB21154:
.L9599:
.LBE21154:
.LBE21180:
	ldr	r5, [sp, #100]
.LBB21181:
.LBB21182:
.LBB21183:
.LBB21184:
	mov	r4, #1
.LBE21184:
.LBE21183:
.LBE21182:
.LBE21181:
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL9986:
	mov	r3, r5
	vldr.32	s13, [r5, #656]
	vldr.32	s14, [r5, #660]
	vldr.32	s15, [r5, #664]
	vldr.32	s11, [r5, #668]
.LVL9987:
	vldr.32	s12, [r5, #672]
	ldr	lr, [r3, #684]	@ float
	add	r3, r3, #540
	ldrsb	r2, [r3]
.LVL9988:
.LBB21196:
.LBI21181:
.LBB21191:
.LBB21188:
.LBI21183:
.LBB21185:
.LBE21185:
.LBE21188:
	ldr	r1, .L9912+128
.LBE21191:
.LBE21196:
	ldrsb	r3, [r3, #1]
.LBB21197:
.LBB21192:
.LBB21189:
.LBB21186:
	ldr	ip, .L9912+124
.LBE21186:
.LBE21189:
.LBE21192:
.LBE21197:
	ldr	r6, [r5, #676]	@ float
	ldr	r5, [r5, #680]	@ float
.LBB21198:
.LBB21193:
.LBB21190:
.LBB21187:
	strb	r4, [ip, r2]
.LVL9989:
.LBE21187:
.LBE21190:
.LBE21193:
.LBE21198:
	mov	r0, #0
.LBB21199:
.LBB21194:
	add	r2, r1, r2, lsl #4
.LVL9990:
.LBE21194:
.LBE21199:
.LBB21200:
.LBB21201:
.LBB21202:
.LBB21203:
	strb	r4, [ip, r3]
.LBE21203:
.LBE21202:
	add	r3, r1, r3, lsl #4
.LBE21201:
.LBE21200:
	ldr	r1, [sp, #72]
.LBB21207:
.LBB21195:
	vstr.32	s13, [r2, #12]
	vstr.32	s14, [r2, #8]
	vstr.32	s15, [r2, #4]
	vstr.32	s11, [r2]
.LVL9991:
.LBE21195:
.LBE21207:
.LBB21208:
.LBI21200:
.LBB21206:
.LBB21205:
.LBI21202:
.LBB21204:
.LBE21204:
.LBE21205:
	vstr.32	s12, [r3, #12]
	str	r6, [r3, #8]	@ float
	str	r5, [r3, #4]	@ float
	str	lr, [r3]	@ float
.LVL9992:
.LBE21206:
.LBE21208:
	bl	C3D_TexBind
.LVL9993:
	ldr	r3, [sp, #68]
	mov	r0, r4
	cmp	r3, #2
	beq	.L9899
	ldr	r4, [sp, #72]
	mov	r1, r4
	bl	C3D_TexBind
.LVL9994:
	mov	r1, r4
	mov	r0, #2
	bl	C3D_TexBind
.LVL9995:
.L9601:
.LBB21209:
	mov	r4, #0
.LVL9996:
.L9602:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL9997:
	mov	lr, r8
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL9998:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r8, r8, #20
	str	r3, [ip]
.LVL9999:
	bne	.L9602
.LBE21209:
	ldr	r3, [sp, #68]
	cmp	r3, #2
	beq	.L9603
	mov	r1, #2
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10000:
	mov	r0, r10
	ldr	r1, [fp, #3608]
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10001:
	add	r3, r10, #20480
	mov	r0, #3
	ldrb	r1, [r3, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10002:
.L9604:
.LBB21210:
	mov	r4, #0
.LVL10003:
.L9605:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10004:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10005:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10006:
	bne	.L9605
.LVL10007:
.L9874:
.LBE21210:
.LBE21291:
.LBE21703:
.LBB21704:
.LBB21466:
.LBB21296:
	mov	r4, #0
	ldr	r3, .L9912+60
.LBE21296:
	ldr	r0, [fp, #3768]
.LBB21297:
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10008:
	str	r4, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10009:
.LBE21297:
	bl	C3D_BindProgram
.LVL10010:
	strb	r4, [r9, #3209]
.LVL10011:
	b	.L9595
.L9884:
.LBE21466:
.LBE21704:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	mov	r0, r10
	cmp	r3, #26
	ldr	r1, [sp, #64]
	beq	.L9900
.LVL10012:
	cmp	r3, #27
	beq	.L9901
	bl	drawProphecyBatch
.LVL10013:
	b	.L9595
.LVL10014:
.L9898:
.LBB21705:
.LBB21292:
.LBB21211:
.LBI21211:
.LBB21212:
.LBI21212:
.LBB21213:
.LBE21213:
.LBE21212:
.LBB21216:
.LBI21216:
.LBB21217:
.LBE21217:
.LBE21216:
.LBB21220:
.LBI21220:
.LBB21221:
.LBE21221:
.LBE21220:
.LBB21223:
.LBI21223:
.LBB21224:
.LBE21224:
.LBE21223:
.LBE21211:
.LBB21234:
.LBI21234:
.LBB21235:
.LBI21235:
.LBB21236:
.LBE21236:
.LBE21235:
.LBB21239:
.LBI21239:
.LBB21240:
.LBE21240:
.LBE21239:
.LBB21243:
.LBI21243:
.LBB21244:
.LBE21244:
.LBE21243:
.LBB21246:
.LBI21246:
.LBB21247:
.LBE21247:
.LBE21246:
.LBB21250:
.LBB21237:
	mvn	r3, #0
	str	r3, [sp, #304]
.LBE21237:
.LBE21250:
.LBB21251:
.LBB21248:
	ldr	r3, [sp, #68]
.LBE21248:
.LBE21251:
.LBE21234:
.LBB21257:
.LBB21258:
	add	r2, sp, #328
.LBE21258:
.LBE21257:
.LBB21261:
.LBB21252:
.LBB21245:
	str	r4, [sp, #300]
.LBE21245:
.LBE21252:
.LBB21253:
.LBB21249:
	str	r3, [sp, #308]
.LVL10015:
.LBE21249:
.LBE21253:
.LBE21261:
.LBB21262:
.LBI21257:
.LBB21259:
.LBE21259:
.LBE21262:
.LBB21263:
.LBB21227:
.LBB21214:
	str	r6, [sp, #288]
.LBE21214:
.LBE21227:
.LBE21263:
.LBB21264:
.LBB21254:
.LBB21238:
	str	r6, [sp, #296]
.LBE21238:
.LBE21254:
.LBE21264:
.LBB21265:
.LBB21260:
	strh	r3, [r2]	@ movhi
.LVL10016:
.LBE21260:
.LBE21265:
.LBB21266:
.LBI21266:
.LBB21267:
.LBE21267:
.LBE21266:
.LBB21269:
.LBB21228:
.LBB21222:
	mov	r3, #4
	str	r3, [sp, #280]
.LBE21222:
.LBE21228:
.LBB21229:
.LBB21215:
	mov	r3, #16
	str	r3, [sp, #276]
.LBE21215:
.LBE21229:
.LBE21269:
.LBB21270:
.LBB21268:
	mov	r3, #3
	add	r2, sp, #332
.LVL10017:
	strh	r3, [r2]	@ movhi
.LVL10018:
.LBE21268:
.LBE21270:
.LBB21271:
.LBI21271:
.LBB21272:
.LBE21272:
.LBE21271:
.LBB21275:
.LBB21276:
	mov	r3, #1
	add	r2, sp, #348
.LVL10019:
	strh	r3, [r2, #2]	@ movhi
.LBE21276:
.LBE21275:
.LBB21279:
.LBB21273:
	ldr	r3, [sp, #336]
.LBE21273:
.LBE21279:
	ldr	r4, [sp, #100]
.LVL10020:
.LBB21280:
.LBB21274:
	bic	r3, r3, #16711680
	bic	r3, r3, #53248
	orr	r3, r3, #8192
	str	r3, [sp, #336]
.LVL10021:
.LBE21274:
.LBE21280:
.LBB21281:
.LBI21275:
.LBB21277:
.LBE21277:
.LBE21281:
.LBB21282:
.LBB21230:
.LBB21218:
	ldr	r3, .L9912+64
.LBE21218:
.LBE21230:
.LBE21282:
	ldr	ip, [sp, #72]
.LBB21283:
.LBB21231:
.LBB21219:
	str	r3, [sp, #272]
.LBE21219:
.LBE21231:
.LBE21283:
.LBB21284:
.LBB21255:
.LBB21241:
	ldr	r3, .L9912+68
.LBE21241:
.LBE21255:
.LBE21284:
	add	lr, r4, #632
.LBB21285:
.LBB21256:
.LBB21242:
	str	r3, [sp, #292]
.LBE21242:
.LBE21256:
.LBE21285:
.LBB21286:
.LBB21232:
.LBB21225:
	ldr	r3, .L9912+72
.LBE21225:
.LBE21232:
.LBE21286:
.LBB21287:
.LBB21278:
	add	r2, r2, #2
.LBE21278:
.LBE21287:
.LBB21288:
.LBB21233:
.LBB21226:
	str	r3, [sp, #284]
.LBE21226:
.LBE21233:
.LBE21288:
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
.LVL10022:
	ldm	ip, {r0, r1}
	stm	lr, {r0, r1}
.LVL10023:
.LBB21289:
.LBI21289:
.LBB21290:
	ldr	r3, [r4, #644]
	orr	r3, r3, #6
	str	r3, [r4, #644]
.LVL10024:
	b	.L9599
.LVL10025:
.L9703:
.LBE21290:
.LBE21289:
.LBE21292:
.LBE21705:
.LBB21706:
.LBB21697:
.LBB21692:
.LBB21687:
.LBB21680:
.LBB21673:
.LBB21668:
.LBB21652:
.LBB21650:
.LBB21648:
	ldr	r3, .L9912+88
.LVL10026:
.L9562:
	ldrb	ip, [r5, #41]	@ zero_extendqisi2
	ldr	lr, .L9912+140
	cmp	ip, #0
	ldr	r1, .L9912+76
	movne	r1, lr
	ldr	ip, [r5, #24]
	str	r0, [sp, #4]
	str	r2, [sp]
	str	r1, [sp, #8]
	mov	r0, r6
.LVL10027:
	mov	r1, #160
	ldr	r2, .L9912+80
.LVL10028:
	str	ip, [sp, #12]
	bl	snprintf
.LVL10029:
	ldr	fp, [r5, #56]
.LVL10030:
.L9565:
.LBE21648:
.LBE21650:
.LBE21652:
.LBE21668:
.LBE21673:
.LBE21680:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10031:
	mov	r5, r0
.LVL10032:
	mov	r2, #40
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10033:
	bl	memset
.LVL10034:
	cmp	fp, #0
	cmpne	r5, fp
	bne	.L9902
.LVL10035:
.L9558:
	ldr	r3, [sp, #68]
	str	r5, [sp, #56]
	str	r3, [sp, #60]
	ldrh	r3, [r4, #8]
	ldr	r0, .L9912+84
	str	r3, [sp, #52]
	ldrh	r3, [r4, #10]
	str	r3, [sp, #48]
	ldrb	r3, [r4, #4]	@ zero_extendqisi2
	and	r3, r3, #15
	str	r3, [sp, #44]
	ldr	r3, [r4]
	vstr.64	d8, [sp, #24]
	vstr.64	d11, [sp, #16]
	vstr.64	d9, [sp, #8]
	vstr.64	d10, [sp]
	str	r3, [sp, #40]
	str	r7, [sp, #32]
	str	r6, [sp, #36]
	ldr	r3, [sp, #64]
	ldr	r2, [r9, #3512]
	ldr	r1, [r8, #348]
	bl	logInfo
.LVL10036:
.LBE21687:
	ldr	r3, [sp, #76]
	add	r7, r7, #1
.LVL10037:
	cmp	r7, r3
	bne	.L9583
	ldr	fp, [sp, #88]
	b	.L9548
.LVL10038:
.L9561:
.LBB21688:
.LBB21681:
.LBB21674:
.LBB21669:
.LBB21653:
.LBB21651:
.LBB21649:
	ldr	ip, .L9912+88
	cmp	r4, r1
	ldr	r3, .L9912+92
.LVL10039:
	moveq	r3, ip
	b	.L9562
.LVL10040:
.L9555:
.LBE21649:
.LBE21651:
.LBE21653:
.LBE21669:
	ldr	r3, .L9912+96
.LBE21674:
.LBE21681:
	mov	r2, #40
.LBB21682:
.LBB21675:
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
.LVL10041:
.LBE21675:
.LBE21682:
	ldr	r0, [sp, #68]
	mov	r1, #0
	bl	memset
.LVL10042:
	mov	r5, #0
	b	.L9558
.LVL10043:
.L9902:
	mov	r3, fp
	mov	r1, #40
	ldr	r2, .L9912+100
	ldr	r0, [sp, #68]
	bl	snprintf
.LVL10044:
	b	.L9558
.LVL10045:
.L9881:
.LBE21688:
.LBE21692:
.LBE21697:
.LBE21706:
.LBB21707:
.LBB21018:
.LBB21010:
	mov	r0, #1
	ldr	r2, [r5]
	strb	r0, [r3, #-1104]
	ldr	r1, [r4]
	ldr	r0, .L9912+104
	bl	logWarn
.LVL10046:
	b	.L9594
.L9880:
.LBE21010:
	mov	r0, #16384
	bl	CtrGpu_canWrapCommandBuffer
.LVL10047:
	cmp	r0, #0
	beq	.L9590
	mov	r0, r10
	bl	flushVertexCache
.LVL10048:
.LBB21011:
.LBI21011:
.LBB21012:
	mov	r3, #0
	str	r3, [r9, #3544]
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9591
	mov	r1, #1
	mov	r0, r10
	bl	reserveGxCommands.part.0.constprop.0
.LVL10049:
.L9591:
.LBE21012:
.LBE21011:
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	bls	.L9585
	mov	r0, #0
	bl	C3D_FrameSplit
.LVL10050:
	bl	CtrGpu_wrapCommandBuffer
.LVL10051:
	mov	r1, #0
	ldr	r2, [sp, #100]
	ldr	r3, [r2, #792]
	add	r3, r3, #1
	str	r3, [r2, #792]
.LBB21013:
	ldr	r3, [r9, #3424]
.LBE21013:
	strb	r1, [r9, #3540]
.LBB21014:
	cmp	r3, r1
.LBE21014:
	strb	r1, [r9, #3552]
.LBB21015:
.LVL10052:
	beq	.L9592
	ldr	r2, [r9, #3420]
	add	r3, r3, r3, lsl #5
	add	r3, r2, r3, lsl #3
.LVL10053:
.L9593:
	strb	r1, [r2, #41]
	add	r2, r2, #264
	cmp	r3, r2
	bne	.L9593
.L9592:
.LBE21015:
.LVL10054:
.LBB21016:
.LBI21016:
.LBB21017:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9585
	mov	r0, r10
	bl	applyAllState
.LVL10055:
	b	.L9585
.LVL10056:
.L9883:
.LBE21017:
.LBE21016:
.LBE21018:
.LBE21707:
.LBB21708:
.LBI21294:
.LBB21467:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10057:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
	add	r0, r10, #15808
	lsrne	r3, r3, #5
.LVL10058:
.LBB21298:
.LBI21298:
.LBB21299:
.LBE21299:
.LBE21298:
	add	r0, r0, #56
.LBB21304:
.LBB21300:
	cmp	r1, r0
	moveq	r2, #0
	andne	r2, r3, #1
	add	r7, sp, #272
.LBE21300:
.LBE21304:
.LBB21305:
	mov	r5, #0
.LBE21305:
.LBB21318:
.LBB21319:
	mov	r4, r7
.LBE21319:
.LBE21318:
.LBB21321:
.LBB21301:
	ldr	lr, [r1, #12]
	rsb	r2, r2, #0
	bic	lr, lr, #6
	and	r2, r2, #6
.LBE21301:
.LBE21321:
	ldr	ip, [r8, #2324]
.LBB21322:
.LBB21302:
	orr	r2, r2, lr
.LBE21302:
.LBE21322:
	ldr	r0, [r8, #2328]
.LBB21323:
.LBB21303:
	str	r2, [r1, #12]
.LVL10059:
.LBE21303:
.LBE21323:
.LBB21324:
.LBI21324:
.LBB21325:
	ldr	r2, [ip, #12]
	rsb	r3, r3, #0
.LVL10060:
	and	r3, r3, #6
.LVL10061:
	bic	r2, r2, #6
	orr	r2, r2, r3
	str	r2, [ip, #12]
.LVL10062:
.LBE21325:
.LBE21324:
.LBB21326:
.LBI21318:
.LBB21320:
	ldr	r2, [r0, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r0, #12]
.LVL10063:
.LBE21320:
.LBE21326:
.LBB21327:
.LBB21306:
.LBB21307:
	str	r1, [sp, #72]
	str	r6, [sp, #76]
.LVL10064:
.L9609:
.LBE21307:
.LBE21306:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10065:
	mov	lr, r6
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21313:
.LBB21308:
	ldr	r2, .L9912+108
.LBE21308:
.LBE21313:
	str	r3, [lr]
.LBB21314:
.LBI21306:
.LBB21309:
	mov	r3, #0
.LBE21309:
.LBE21314:
	add	r4, r4, #20
.LBB21315:
.LBB21310:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21310:
.LBE21315:
	add	r5, r5, #1
.LVL10066:
	cmp	r5, #6
.LBB21316:
.LBB21311:
	strd	r2, [r4, #-8]
.LBE21311:
.LBE21316:
	add	r6, r6, #20
.LBB21317:
.LBB21312:
	str	r3, [r4, #-12]
.LBE21312:
.LBE21317:
.LVL10067:
	bne	.L9609
.LBE21327:
	ldrb	r2, [r8, #2320]	@ zero_extendqisi2
	ldrb	r3, [r8, #2396]	@ zero_extendqisi2
	cmp	r2, #1
	ldr	r1, [sp, #72]
	ldr	r6, [sp, #76]
	lsl	r3, r3, #24
.LVL10068:
	beq	.L9903
	cmp	r2, #4
	beq	.L9904
.LVL10069:
.LBB21328:
.LBI21328:
.LBB21329:
.LBE21329:
.LBE21328:
.LBB21331:
.LBB21332:
	mov	r2, #95
.LBE21332:
.LBE21331:
.LBB21335:
.LBB21336:
	str	r3, [sp, #344]
.LBE21336:
.LBE21335:
.LBB21338:
.LBB21339:
	mov	r3, #1
.LVL10070:
.LBE21339:
.LBE21338:
.LBB21342:
.LBB21333:
	add	r0, sp, #312
	strh	r2, [r0]	@ movhi
.LBE21333:
.LBE21342:
.LBB21343:
.LBB21340:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE21340:
.LBE21343:
.LBB21344:
.LBB21345:
	add	r2, sp, #340
	strh	r3, [r2]	@ movhi
.LBE21345:
.LBE21344:
.LBB21347:
.LBB21348:
	mov	r3, #239
	add	r2, sp, #332
	strh	r3, [r2]	@ movhi
.LBE21348:
.LBE21347:
.LBB21350:
.LBB21351:
	ldr	r3, [sp, #296]
.LBE21351:
.LBE21350:
.LBB21354:
.LBB21355:
	add	r0, sp, #316
.LBE21355:
.LBE21354:
.LBB21361:
.LBB21352:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #512
	str	r3, [sp, #296]
.LBE21352:
.LBE21361:
.LBB21362:
.LBB21356:
	add	r3, sp, #316
	ldrh	r2, [r3]
.LBE21356:
.LBE21362:
.LBB21363:
.LBB21364:
	add	r3, sp, #336
	ldrh	r3, [r3]
.LBE21364:
.LBE21363:
.LBB21369:
.LBB21357:
	bic	r2, r2, #4032
	bic	r2, r2, #15
.LBE21357:
.LBE21369:
.LBB21370:
.LBB21365:
	bic	r3, r3, #4048
.LBE21365:
.LBE21370:
.LBB21371:
.LBB21358:
	orr	r2, r2, #48
.LBE21358:
.LBE21371:
.LBB21372:
.LBB21366:
	bic	r3, r3, #15
.LBE21366:
.LBE21372:
.LBB21373:
.LBB21359:
	strh	r2, [r0]	@ movhi
.LBE21359:
.LBE21373:
.LBB21374:
.LBB21367:
	orr	r3, r3, #32
	add	r2, sp, #336
	strh	r3, [r2]	@ movhi
.LBE21367:
.LBE21374:
.LBB21375:
.LBB21330:
	ldr	r3, .L9912+112
	str	r3, [sp, #272]
.LVL10071:
.LBE21330:
.LBE21375:
.LBB21376:
.LBI21376:
.LBB21377:
	ldr	r3, .L9912+160
	str	r3, [sp, #280]
.LVL10072:
.LBE21377:
.LBE21376:
.LBB21378:
.LBI21378:
.LBB21379:
.LBE21379:
.LBE21378:
.LBB21381:
.LBI21350:
.LBB21353:
.LBE21353:
.LBE21381:
.LBB21382:
.LBI21382:
.LBB21383:
.LBE21383:
.LBE21382:
.LBB21385:
.LBB21380:
	ldr	r3, .L9912+116
	str	r3, [sp, #292]
.LBE21380:
.LBE21385:
.LBB21386:
.LBB21384:
	ldr	r3, .L9912+120
	str	r3, [sp, #300]
.LVL10073:
.LBE21384:
.LBE21386:
.LBB21387:
.LBI21331:
.LBB21334:
.LBE21334:
.LBE21387:
.LBB21388:
.LBI21354:
.LBB21360:
.LBE21360:
.LBE21388:
.LBB21389:
.LBI21338:
.LBB21341:
.LBE21341:
.LBE21389:
.LBB21390:
.LBI21347:
.LBB21349:
.LBE21349:
.LBE21390:
.LBB21391:
.LBI21363:
.LBB21368:
.LBE21368:
.LBE21391:
.LBB21392:
.LBI21344:
.LBB21346:
.LBE21346:
.LBE21392:
.LBB21393:
.LBI21335:
.LBB21337:
.L9611:
.LBE21337:
.LBE21393:
	ldr	r0, [r8, #2312]
	str	r1, [sp, #68]
	bl	C3D_BindProgram
.LVL10074:
.LBB21394:
.LBB21395:
.LBB21396:
.LBB21397:
.LBB21398:
.LBB21399:
	mov	lr, #1
.LBE21399:
.LBE21398:
.LBE21397:
.LBE21396:
	add	r0, r10, #22784
	ldrsb	r3, [r0, #12]
	ldr	ip, .L9912+124
	ldr	r2, .L9912+128
	ldr	r1, [sp, #68]
	add	ip, r3, ip
	add	r2, r2, r3, lsl #4
	add	r3, r0, #28
	add	r0, r0, #92
.LVL10075:
.L9613:
	vldr.32	s14, [r3]
	vldr.32	s15, [r3, #4]
	ldr	r5, [r3, #8]	@ float
	ldr	r4, [r3, #12]	@ float
.LVL10076:
.LBB21406:
.LBI21396:
.LBB21404:
.LBB21402:
.LBI21398:
.LBB21400:
.LBE21400:
.LBE21402:
.LBE21404:
.LBE21406:
.LBE21395:
	add	r3, r3, #16
.LVL10077:
	cmp	r3, r0
.LBB21408:
.LBB21407:
.LBB21405:
	vstr.32	s14, [r2, #12]
	vstr.32	s15, [r2, #8]
	str	r5, [r2, #4]	@ float
.LBB21403:
.LBB21401:
	strb	lr, [ip], #1
.LVL10078:
.LBE21401:
.LBE21403:
	str	r4, [r2], #16	@ float
.LVL10079:
.LBE21405:
.LBE21407:
.LBE21408:
	bne	.L9613
.LBE21394:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10080:
	mov	r0, #1
	ldr	r1, [r8, #2324]
	bl	C3D_TexBind
.LVL10081:
	mov	r0, #2
	ldr	r1, [r8, #2328]
	bl	C3D_TexBind
.LVL10082:
.LBB21409:
	mov	r4, #0
.LVL10083:
.L9614:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10084:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10085:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10086:
	bne	.L9614
.LBE21409:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9615
.LVL10087:
.LBB21410:
.LBI21410:
.LBB21411:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9615
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L9905
.LVL10088:
.L9615:
.LBE21411:
.LBE21410:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10089:
.L9616:
.LBB21412:
	mov	r4, #0
.LVL10090:
.L9617:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10091:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10092:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10093:
	bne	.L9617
	b	.L9874
.LVL10094:
.L9603:
.LBE21412:
.LBE21467:
.LBE21708:
.LBB21709:
.LBB21293:
	mov	r5, #1
	mov	r2, r4
	mov	r4, #0
.LVL10095:
	mov	r3, #7
	mov	r1, r4
	mov	r0, r4
	strd	r4, [sp]
	bl	C3D_AlphaBlend
.LVL10096:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10097:
	mov	r2, r5
	mov	r3, r4
	mov	r1, r4
	mov	r0, r4
	str	r4, [sp, #4]
	str	r5, [sp]
	bl	C3D_AlphaBlend
.LVL10098:
	b	.L9604
.LVL10099:
.L9899:
	add	r1, r10, #29184
	add	r1, r1, #120
	bl	C3D_TexBind
.LVL10100:
	b	.L9601
.LVL10101:
.L9706:
.LBE21293:
.LBE21709:
.LBB21710:
.LBB21698:
.LBB21693:
.LBB21689:
.LBB21683:
.LBB21676:
.LBB21670:
.LBB21665:
.LBB21660:
	mov	r0, #120
	mov	fp, #0
.LVL10102:
.L9570:
	ldrb	r2, [r5, #22]	@ zero_extendqisi2
.LVL10103:
	add	r3, r5, fp
	ldrb	ip, [r3, #76]	@ zero_extendqisi2
	ldrb	lr, [r5, #20]	@ zero_extendqisi2
	ldr	r3, .L9912+140
	cmp	r2, #0
	ldr	r1, .L9912+144
	moveq	r1, r3
	cmp	lr, #0
	ldr	r2, .L9912+148
	moveq	r2, r3
	cmp	ip, #0
	ldr	lr, .L9912+152
	movne	lr, r3
	ldmib	r5, {r3, ip}
	str	lr, [sp, #84]
	ldr	lr, [r5, #84]
	str	lr, [sp, #36]
	ldrsh	lr, [r5, #14]
	str	lr, [sp, #32]
	ldrsh	lr, [r5, #12]
	str	lr, [sp, #28]
	ldrsh	lr, [r5, #18]
	str	lr, [sp, #24]
	ldrsh	lr, [r5, #16]
	str	r0, [sp, #4]
	str	lr, [sp, #20]
	ldr	lr, [sp, #84]
	str	r1, [sp, #8]
	str	r2, [sp, #12]
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L9912+156
	str	ip, [sp]
	str	lr, [sp, #16]
	add	r5, r5, fp, lsl #2
.LVL10104:
	bl	snprintf
.LVL10105:
	ldr	fp, [r5, #92]
.LVL10106:
	b	.L9565
.LVL10107:
.L9903:
.LBE21660:
.LBE21665:
.LBE21670:
.LBE21676:
.LBE21683:
.LBE21689:
.LBE21693:
.LBE21698:
.LBE21710:
.LBB21711:
.LBB21468:
.LBB21413:
.LBI21413:
.LBB21414:
.LBE21414:
.LBE21413:
.LBB21416:
.LBI21416:
.LBB21417:
.LBE21417:
.LBE21416:
.LBB21420:
.LBI21420:
.LBB21421:
.LBE21421:
.LBE21420:
.LBB21423:
.LBB21424:
	str	r3, [sp, #304]
.LBE21424:
.LBE21423:
.LBB21426:
.LBB21418:
	ldr	r3, [sp, #276]
.LVL10108:
.LBE21418:
.LBE21426:
.LBB21427:
.LBB21428:
	add	r2, sp, #296
.LBE21428:
.LBE21427:
.LBB21431:
.LBB21419:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #276]
.LBE21419:
.LBE21431:
.LBB21432:
.LBB21429:
	add	r3, sp, #296
	ldrh	r3, [r3]
	bic	r3, r3, #4048
	bic	r3, r3, #15
	orr	r3, r3, #32
	strh	r3, [r2]	@ movhi
.LBE21429:
.LBE21432:
.LBB21433:
.LBB21422:
	ldr	r3, .L9912+160
	str	r3, [sp, #280]
.LVL10109:
.LBE21422:
.LBE21433:
.LBB21434:
.LBI21434:
.LBB21435:
.LBE21435:
.LBE21434:
.LBB21437:
.LBB21438:
	str	r3, [sp, #300]
.LBE21438:
.LBE21437:
.LBB21440:
.LBB21415:
	ldr	r3, .L9912+164
	str	r3, [sp, #272]
.LBE21415:
.LBE21440:
.LBB21441:
.LBB21436:
	ldr	r3, .L9912+168
	str	r3, [sp, #292]
.LVL10110:
.LBE21436:
.LBE21441:
.LBB21442:
.LBI21427:
.LBB21430:
.LBE21430:
.LBE21442:
.LBB21443:
.LBI21437:
.LBB21439:
.LBE21439:
.LBE21443:
.LBB21444:
.LBI21423:
.LBB21425:
	b	.L9611
.LVL10111:
.L9885:
.LBE21425:
.LBE21444:
.LBE21468:
.LBE21711:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawShoujoBatch
.LVL10112:
	b	.L9595
.L9886:
.LVL10113:
.LBB21712:
.LBI21712:
.LBB21713:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r6, [fp, #3644]
.LVL10114:
	cmp	r3, #0
	beq	.L9623
.LVL10115:
	cmp	r3, #2
	bne	.L9625
.LVL10116:
.L9624:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r6, r3
	movne	r3, #6
	moveq	r3, #0
.L9626:
.LVL10117:
.LBB21714:
.LBI21714:
.LBB21715:
.LBE21715:
.LBE21714:
.LBB21717:
	mov	r5, #0
	add	r2, sp, #272
.LBE21717:
.LBB21726:
.LBB21716:
	mov	r4, r2
	str	r2, [sp, #72]
	ldr	r2, [r6, #12]
	add	r7, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r7, [sp, #68]
	str	r3, [r6, #12]
.LVL10118:
.LBE21716:
.LBE21726:
.LBB21727:
.L9627:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10119:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21718:
.LBB21719:
	ldr	r2, .L9914+4
.LBE21719:
.LBE21718:
	str	r3, [lr]
.LBB21723:
.LBI21718:
.LBB21720:
	mov	r3, #0
.LBE21720:
.LBE21723:
	add	r4, r4, #20
.LBB21724:
.LBB21721:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21721:
.LBE21724:
	add	r5, r5, #1
.LVL10120:
	cmp	r5, #6
.LBB21725:
.LBB21722:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE21722:
.LBE21725:
.LVL10121:
	bne	.L9627
.LBE21727:
.LVL10122:
.LBB21728:
.LBI21728:
.LBB21729:
.LBE21729:
.LBE21728:
.LBB21732:
.LBB21730:
	ldr	r3, .L9914+8
.LBE21730:
.LBE21732:
	ldr	r0, [r8, #2312]
.LBB21733:
.LBB21731:
	str	r3, [sp, #272]
.LVL10123:
.LBE21731:
.LBE21733:
.LBB21734:
.LBI21734:
.LBB21735:
	ldr	r3, .L9914+12
	str	r3, [sp, #280]
.LVL10124:
.LBE21735:
.LBE21734:
	bl	C3D_BindProgram
.LVL10125:
.LBB21736:
	mov	ip, #0
.LBB21737:
.LBB21738:
.LBB21739:
.LBB21740:
.LBB21741:
	mov	lr, #1
.LBE21741:
.LBE21740:
.LBE21739:
.LBE21738:
	add	r3, r10, #22784
	ldrsb	r3, [r3, #12]
	ldr	r0, .L9914+16
	ldr	r2, .L9914+20
	add	r0, r3, r0
	add	r2, r2, r3, lsl #4
.LVL10126:
.L9628:
	and	r3, ip, #1
	add	r3, r10, r3, lsl #4
	add	r3, r3, #22528
	ldr	r5, [r3, #116]	@ float
	ldr	r4, [r3, #120]	@ float
	ldr	r1, [r3, #124]	@ float
.LBE21737:
	add	ip, ip, #1
.LVL10127:
.LBB21748:
	ldr	r3, [r3, #128]	@ float
.LBE21748:
	cmp	ip, #4
.LBB21749:
.LVL10128:
.LBB21747:
.LBI21738:
.LBB21746:
.LBB21744:
.LBI21740:
.LBB21742:
.LBE21742:
.LBE21744:
	str	r5, [r2, #12]	@ float
	str	r4, [r2, #8]	@ float
	str	r1, [r2, #4]	@ float
.LBB21745:
.LBB21743:
	strb	lr, [r0], #1
.LVL10129:
.LBE21743:
.LBE21745:
	str	r3, [r2], #16	@ float
.LVL10130:
.LBE21746:
.LBE21747:
.LBE21749:
	bne	.L9628
.LBE21736:
.LBB21750:
	mov	r4, #0
.LBE21750:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10131:
	mov	r1, r6
	mov	r0, #1
	bl	C3D_TexBind
.LVL10132:
.LBB21751:
	ldr	r5, [sp, #72]
.LVL10133:
.L9629:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10134:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10135:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10136:
	bne	.L9629
.LBE21751:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9630
.LVL10137:
.LBB21752:
.LBI21752:
.LBB21753:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9630
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L9906
.LVL10138:
.L9630:
.LBE21753:
.LBE21752:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10139:
.L9631:
.LBB21754:
	mov	r4, #0
.LVL10140:
.L9632:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10141:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10142:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10143:
	bne	.L9632
	b	.L9875
.LVL10144:
.L9623:
.LBE21754:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9624
.LVL10145:
.L9625:
.LBE21713:
.LBE21712:
.LBB21758:
.LBB21469:
.LBB21445:
	mov	r3, #0
	b	.L9626
.LVL10146:
.L9888:
.LBE21445:
.LBE21469:
.LBE21758:
.LBB21759:
.LBI21759:
.LBB21760:
.LBB21761:
	mov	r7, r4
	add	r2, sp, #272
.LBE21761:
	mov	r4, r2
.LBB21770:
.LBB21762:
.LBB21763:
	mov	r5, r7
	add	r3, sp, #152
.LBE21763:
.LBE21762:
.LBE21770:
	ldr	r6, [fp, #3644]
.LVL10147:
.LBB21771:
	str	r3, [sp, #76]
	str	r2, [sp, #72]
.LBE21771:
	str	r3, [sp, #68]
.LVL10148:
.L9644:
.LBB21772:
	mov	r0, r7
	bl	C3D_GetTexEnv
.LVL10149:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r4, r4, #20
	str	r3, [lr]
.LBB21767:
.LBI21762:
.LBB21764:
	ldr	r3, .L9914+4
.LBE21764:
.LBE21767:
	add	r7, r7, #1
.LVL10150:
.LBB21768:
.LBB21765:
	str	r3, [r4, #-20]
	mvn	r3, #0
.LBE21765:
.LBE21768:
	cmp	r7, #6
.LBB21769:
.LBB21766:
	stmdb	r4, {r3, r5}
	str	r5, [r4, #-16]
	str	r5, [r4, #-12]
.LBE21766:
.LBE21769:
.LVL10151:
	bne	.L9644
.LBE21772:
	ldrb	r7, [r8, #2401]	@ zero_extendqisi2
.LVL10152:
	cmp	r7, #1
	beq	.L9907
	cmp	r7, #2
	str	r5, [sp]
	beq	.L9908
.LVL10153:
.LBB21773:
.LBI21773:
.LBB21774:
.LBE21774:
.LBE21773:
.LBB21777:
.LBI21777:
.LBB21778:
	mov	r4, #1
.LBE21778:
.LBE21777:
	mov	r1, #0
.LBB21781:
.LBB21775:
	ldr	r3, .L9914+24
.LBE21775:
.LBE21781:
.LBB21782:
.LBB21779:
	add	r0, sp, #280
.LBE21779:
.LBE21782:
	mov	r2, #4
.LBB21783:
.LBB21776:
	str	r3, [sp, #272]
.LBE21776:
.LBE21783:
	str	r4, [sp, #4]
	mov	r3, #2
.LBB21784:
.LBB21780:
	strh	r4, [r0]	@ movhi
.LVL10154:
.LBE21780:
.LBE21784:
	mov	r0, r1
	bl	C3D_AlphaBlend
.LVL10155:
	ldr	r6, [sp, #100]
.LVL10156:
	add	r5, r10, #22784
	ldr	r0, [r6, #536]
	bl	C3D_BindProgram
.LVL10157:
.LBB21785:
.LBB21786:
	mov	r1, #1065353216
	mov	r2, #0
.LBE21786:
.LBE21785:
	add	ip, r6, #540
	ldrsb	ip, [ip]
.LVL10158:
.LBB21796:
.LBI21785:
.LBB21793:
.LBB21787:
.LBI21787:
.LBB21788:
.LBE21788:
.LBE21787:
	ldr	r3, .L9914+20
.LBB21791:
.LBB21789:
	ldr	lr, .L9914+16
.LBE21789:
.LBE21791:
	add	r3, r3, ip, lsl #4
.LBE21793:
.LBE21796:
	mov	r0, #0
.LBB21797:
.LBB21794:
	str	r1, [r3, #12]	@ float
	str	r1, [r3, #8]	@ float
.LBE21794:
.LBE21797:
	add	r1, r5, #112
.LBB21798:
.LBB21795:
.LBB21792:
.LBB21790:
	strb	r4, [lr, ip]
.LVL10159:
.LBE21790:
.LBE21792:
	str	r2, [r3, #4]	@ float
	str	r2, [r3]	@ float
.LVL10160:
.LBE21795:
.LBE21798:
	bl	C3D_TexBind
.LVL10161:
	mov	r0, r4
	add	r1, r5, #136
	bl	C3D_TexBind
.LVL10162:
.L9648:
.LBB21799:
	mov	r4, #0
	ldr	r5, [sp, #72]
.LVL10163:
.L9650:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10164:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10165:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10166:
	bne	.L9650
.LBE21799:
.LBB21800:
	mov	r4, #0
.LVL10167:
.LBE21800:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10168:
.LBB21801:
	ldr	r5, [sp, #76]
.LVL10169:
.L9651:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10170:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10171:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10172:
	bne	.L9651
.LBE21801:
	cmp	r7, #2
	beq	.L9652
.LVL10173:
.LBB21802:
	mov	r1, #0
	ldr	r3, .L9914+28
.LBE21802:
	ldr	r0, [fp, #3768]
.LBB21803:
	str	r1, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10174:
	str	r1, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10175:
.LBE21803:
	bl	C3D_BindProgram
.LVL10176:
.L9652:
	ldrb	r3, [r8, #2401]	@ zero_extendqisi2
	cmp	r3, #1
	beq	.L9653
	mov	r0, r10
	bl	applyBlend
.LVL10177:
.L9653:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L9595
.L9887:
.LBE21760:
.LBE21759:
.LVL10178:
.LBB21886:
.LBI21886:
.LBB21887:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10179:
	cmp	r3, #0
	beq	.L9634
.LVL10180:
	cmp	r3, #2
	bne	.L9636
.LVL10181:
.L9635:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r1, r3
	movne	r3, #6
	moveq	r3, #0
.L9637:
.LVL10182:
.LBB21888:
.LBI21888:
.LBB21889:
	add	r7, sp, #272
.LBE21889:
.LBE21888:
.LBB21891:
	mov	r5, #0
.LBE21891:
.LBB21900:
.LBB21890:
	mov	r4, r7
	ldr	r2, [r1, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r1, #12]
.LVL10183:
.LBE21890:
.LBE21900:
.LBB21901:
.L9638:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10184:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21892:
.LBB21893:
	ldr	r2, .L9914+4
.LBE21893:
.LBE21892:
	str	r3, [lr]
.LBB21897:
.LBI21892:
.LBB21894:
	mov	r3, #0
.LBE21894:
.LBE21897:
	add	r4, r4, #20
.LBB21898:
.LBB21895:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21895:
.LBE21898:
	add	r5, r5, #1
.LVL10185:
	cmp	r5, #6
.LBB21899:
.LBB21896:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE21896:
.LBE21899:
.LVL10186:
	bne	.L9638
.LBE21901:
.LVL10187:
.LBB21902:
.LBI21902:
.LBB21903:
.LBE21903:
.LBE21902:
.LBB21905:
.LBI21905:
.LBB21906:
.LBE21906:
.LBE21905:
.LBB21908:
.LBI21908:
.LBB21909:
.LBE21909:
.LBE21908:
.LBB21912:
.LBB21913:
	mov	r1, #62
.LBE21913:
.LBE21912:
.LBB21916:
.LBB21910:
	mov	r3, #2
.LBE21910:
.LBE21916:
.LBB21917:
.LBB21918:
	mov	r2, #253
.LBE21918:
.LBE21917:
.LBB21921:
.LBB21914:
	add	r0, sp, #292
	strh	r1, [r0]	@ movhi
.LBE21914:
.LBE21921:
.LBB21922:
.LBB21911:
	add	r1, sp, #288
	strh	r3, [r1]	@ movhi
.LVL10188:
.LBE21911:
.LBE21922:
.LBB21923:
.LBB21924:
	add	r1, sp, #308
	strh	r3, [r1]	@ movhi
.LBE21924:
.LBE21923:
.LBB21926:
.LBB21919:
	add	r1, sp, #312
	strh	r2, [r1]	@ movhi
.LBE21919:
.LBE21926:
.LBB21927:
.LBB21928:
	add	r1, sp, #372
	strh	r2, [r1, #2]	@ movhi
.LBE21928:
.LBE21927:
.LBB21931:
.LBB21932:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE21932:
.LBE21931:
.LBB21934:
.LBB21935:
	add	r2, sp, #328
	strh	r3, [r2]	@ movhi
.LBE21935:
.LBE21934:
.LBB21937:
.LBB21938:
	mov	r3, #5
	add	r2, sp, #300
	strh	r3, [r2]	@ movhi
.LBE21938:
.LBE21937:
.LBB21940:
.LBB21941:
	ldr	r3, [sp, #336]
.LBE21941:
.LBE21940:
.LBB21944:
	mov	r4, #0
.LBE21944:
.LBB21945:
.LBB21942:
	bic	r3, r3, #16449536
	bic	r3, r3, #53248
	orr	r3, r3, #270336
	str	r3, [sp, #336]
.LBE21942:
.LBE21945:
.LBB21946:
.LBB21947:
	ldr	r3, [sp, #376]
.LBE21947:
.LBE21946:
.LBB21950:
.LBB21929:
	add	r1, r1, #2
.LBE21929:
.LBE21950:
.LBB21951:
.LBB21948:
	bic	r3, r3, #16646144
	bic	r3, r3, #61440
	orr	r3, r3, #65536
	str	r3, [sp, #376]
.LBE21948:
.LBE21951:
.LBB21952:
.LBB21953:
	ldr	r3, [sp, #356]
	and	r3, r3, #-16777216
	orr	r3, r3, #25088
	str	r3, [sp, #356]
.LBE21953:
.LBE21952:
.LBB21955:
.LBB21956:
	ldr	r3, .L9914+32
	str	r3, [sp, #340]
.LBE21956:
.LBE21955:
.LBB21958:
.LBB21959:
	str	r3, [sp, #348]
.LBE21959:
.LBE21958:
.LBB21961:
.LBB21904:
	ldr	r3, .L9914+36
	str	r3, [sp, #272]
.LVL10189:
.LBE21904:
.LBE21961:
.LBB21962:
.LBB21907:
	ldr	r3, .L9914+40
	str	r3, [sp, #280]
.LVL10190:
.LBE21907:
.LBE21962:
.LBB21963:
.LBI21963:
.LBB21964:
	ldr	r3, [r8, #2284]
	str	r3, [sp, #284]
.LVL10191:
.LBE21964:
.LBE21963:
.LBB21965:
.LBI21912:
.LBB21915:
.LBE21915:
.LBE21965:
.LBB21966:
.LBI21937:
.LBB21939:
.LBE21939:
.LBE21966:
.LBB21967:
.LBI21923:
.LBB21925:
.LBE21925:
.LBE21967:
.LBB21968:
.LBI21968:
.LBB21969:
	ldr	r3, [r8, #2288]
	str	r3, [sp, #304]
.LVL10192:
.LBE21969:
.LBE21968:
.LBB21970:
.LBI21917:
.LBB21920:
.LBE21920:
.LBE21970:
.LBB21971:
.LBI21931:
.LBB21933:
.LBE21933:
.LBE21971:
.LBB21972:
.LBI21934:
.LBB21936:
.LBE21936:
.LBE21972:
.LBB21973:
.LBI21973:
.LBB21974:
.LBE21974:
.LBE21973:
.LBB21976:
.LBI21955:
.LBB21957:
.LBE21957:
.LBE21976:
.LBB21977:
.LBI21958:
.LBB21960:
.LBE21960:
.LBE21977:
.LBB21978:
.LBI21940:
.LBB21943:
.LBE21943:
.LBE21978:
.LBB21979:
.LBI21979:
.LBB21980:
.LBE21980:
.LBE21979:
.LBB21982:
.LBI21952:
.LBB21954:
.LBE21954:
.LBE21982:
.LBB21983:
.LBI21983:
.LBB21984:
.LBE21984:
.LBE21983:
.LBB21986:
.LBB21975:
	ldr	r3, .L9914+44
	str	r3, [sp, #332]
.LBE21975:
.LBE21986:
.LBB21987:
.LBB21981:
	add	r3, r3, #3552
	add	r3, r3, #4
	str	r3, [sp, #352]
.LBE21981:
.LBE21987:
.LBB21988:
.LBB21985:
	ldr	r3, .L9914+48
	str	r3, [sp, #360]
.LVL10193:
.LBE21985:
.LBE21988:
.LBB21989:
.LBI21989:
.LBB21990:
.LBE21990:
.LBE21989:
.LBB21992:
.LBI21992:
.LBB21993:
	ldr	r3, [r8, #2292]
	str	r3, [sp, #364]
.LVL10194:
.LBE21993:
.LBE21992:
.LBB21994:
.LBI21994:
.LBB21995:
.LBE21995:
.LBE21994:
.LBB21997:
.LBI21927:
.LBB21930:
.LBE21930:
.LBE21997:
.LBB21998:
.LBI21946:
.LBB21949:
.LBE21949:
.LBE21998:
.LBB21999:
.LBB21991:
	ldr	r3, .L9914+52
	str	r3, [sp, #370]	@ unaligned
.LBE21991:
.LBE21999:
.LBB22000:
.LBB21996:
	ldr	r3, .L9914+12
	str	r3, [sp, #380]
.LVL10195:
.LBE21996:
.LBE22000:
.LBB22001:
.L9639:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10196:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10197:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10198:
	bne	.L9639
.LBE22001:
	mov	r1, #1
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10199:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L9640
.LVL10200:
.LBB22002:
.LBI22002:
.LBB22003:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9640
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L9909
.LVL10201:
.L9640:
.LBE22003:
.LBE22002:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10202:
.L9641:
	mov	r0, #3
	ldrb	r1, [r8, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10203:
.LBB22004:
	mov	r4, #0
.LVL10204:
.L9642:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10205:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10206:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10207:
	bne	.L9642
	b	.L9653
.LVL10208:
.L9904:
.LBE22004:
.LBE21887:
.LBE21886:
.LBB22007:
.LBB21470:
.LBB21446:
.LBI21446:
.LBB21447:
.LBE21447:
.LBE21446:
.LBB21449:
.LBB21450:
	ldr	r3, [sp, #296]
.LVL10209:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #296]
.LVL10210:
.LBE21450:
.LBE21449:
.LBB21452:
.LBB21453:
	ldr	r3, .L9914+12
	str	r3, [sp, #280]
.LBE21453:
.LBE21452:
.LBB21455:
.LBB21456:
	str	r3, [sp, #300]
.LBE21456:
.LBE21455:
.LBB21458:
.LBB21448:
	ldr	r3, .L9914+56
	str	r3, [sp, #272]
.LVL10211:
.LBE21448:
.LBE21458:
.LBB21459:
.LBI21452:
.LBB21454:
.LBE21454:
.LBE21459:
.LBB21460:
.LBI21460:
.LBB21461:
.LBE21461:
.LBE21460:
.LBB21463:
.LBI21449:
.LBB21451:
.LBE21451:
.LBE21463:
.LBB21464:
.LBI21455:
.LBB21457:
.LBE21457:
.LBE21464:
.LBB21465:
.LBB21462:
	ldr	r3, .L9914+60
	str	r3, [sp, #292]
	b	.L9611
.LVL10212:
.L9905:
.LBE21462:
.LBE21465:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10213:
	b	.L9616
.LVL10214:
.L9901:
.LBE21470:
.LBE22007:
	bl	drawHologramBatch
.LVL10215:
	b	.L9595
.LVL10216:
.L9900:
	bl	drawTexScrollBatch
.LVL10217:
	b	.L9595
.LVL10218:
.L9894:
.LBB22008:
.LBB21699:
.LBB21694:
.LBB21690:
.LBB21684:
.LBB21677:
.LBB21671:
.LBB21666:
.LBB21661:
	mov	r0, #121
	mov	fp, #1
	b	.L9570
.LVL10219:
.L9863:
.LBE21661:
.LBE21666:
.LBE21671:
.LBE21677:
.LBE21684:
.LBE21690:
.LBE21694:
.LBE21699:
.LBE22008:
.LBB22009:
.LBB21570:
.LBB21569:
.LBB21530:
.LBB21528:
	cmp	r3, #255
.LBB21525:
.LBB21520:
.LBB21515:
.LBB21512:
	movne	r5, #255
.LBE21512:
.LBE21515:
.LBE21520:
.LBE21525:
	bne	.L9693
.LVL10220:
.L9669:
.LBB21526:
.LBB21521:
.LBB21516:
.LBB21513:
	mov	r3, #-16777216
	b	.L9694
.LVL10221:
.L9862:
.LBE21513:
.LBE21516:
.LBE21521:
.LBE21526:
	cmp	r3, #0
	bne	.L9693
.LVL10222:
.L9667:
.LBB21527:
.LBB21522:
.LBB21517:
.LBB21514:
	mov	r3, #0
	b	.L9694
.LVL10223:
.L9890:
.LBE21514:
.LBE21517:
.LBE21522:
.LBE21527:
.LBE21528:
.LBE21530:
.LBE21569:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10224:
	b	.L9673
.LVL10225:
.L9634:
.LBE21570:
.LBE22009:
.LBB22010:
.LBB22005:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9635
.LVL10226:
.L9636:
.LBE22005:
.LBE22010:
.LBB22011:
.LBB21756:
.LBB21755:
	mov	r3, #0
	b	.L9637
.LVL10227:
.L9550:
.LBE21755:
.LBE21756:
.LBE22011:
.LBB22012:
.LBB21700:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	movne	r1, #1
	strne	r1, [sp, #76]
	bne	.L9552
	b	.L9548
.LVL10228:
.L9700:
.LBB21695:
	mov	r1, #1
	b	.L9551
.LVL10229:
.L9655:
.LBE21695:
.LBE21700:
.LBE22012:
.LBB22013:
	cmp	r3, #0
	beq	.L9675
.LVL10230:
	cmp	r3, #2
	bne	.L9677
.LVL10231:
.L9676:
	add	r3, r10, #15808
	add	r3, r3, #56
	subs	r3, r7, r3
	movne	r3, #1
.L9678:
.LVL10232:
.LBB22014:
.LBI22014:
.LBB22015:
	ldr	r2, [r7, #12]
.LBE22015:
.LBE22014:
	ldrb	r5, [fp, #3772]	@ zero_extendqisi2
.LBB22018:
.LBB22016:
	rsb	r3, r3, #0
.LVL10233:
	and	r3, r3, #6
.LVL10234:
	bic	r2, r2, #6
	orr	r3, r2, r3
.LBE22016:
.LBE22018:
	cmp	r5, #0
.LBB22019:
.LBB22017:
	str	r3, [r7, #12]
.LVL10235:
.LBE22017:
.LBE22019:
	beq	.L9679
	ldr	r2, [fp, #3768]
	ldr	r3, [fp, #424]
	cmp	r2, r3
	beq	.L9680
.LVL10236:
.LBB22020:
	ldr	r3, .L9914+64
	ldrb	r2, [r3, #-1103]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L9910
.L9681:
.LBE22020:
	ldr	r0, [fp, #424]
	bl	C3D_BindProgram
.LVL10237:
.L9679:
	mov	r4, r5
.L9680:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	sub	r3, r3, #12
	cmp	r3, #1
	bls	.L9682
.L9684:
	mov	r6, #1
.L9683:
.LVL10238:
.LBB22021:
	mov	r5, #0
.LBB22022:
	add	r7, r10, #20992
	add	r7, r7, #124
.LVL10239:
.L9690:
.LBE22022:
	cmp	r6, #1
	beq	.L9685
.LBB22023:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10240:
	ldrb	r2, [r7, r5]	@ zero_extendqisi2
	mov	r1, #1
	cmp	r2, #0
	movne	r2, #1
	lslne	r2, r2, r5
	cmp	r5, #0
	ldrbeq	r3, [r8, #639]	@ zero_extendqisi2
	mov	r0, #0
	orreq	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10241:
.L9685:
.LBE22023:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3644]
	cmp	r3, #0
	beq	.L9688
.LVL10242:
.LBB22024:
.LBI22024:
.LBB22025:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L9688
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L9911
.LVL10243:
.L9688:
.LBE22025:
.LBE22024:
	mov	r0, r10
	ldr	r3, [sp, #64]
	ldr	r2, [fp, #3608]
	bl	drawWithTexture
.LVL10244:
.L9689:
	add	r5, r5, #1
.LVL10245:
	cmp	r6, r5
	bne	.L9690
.LBE22021:
	cmp	r6, #1
	beq	.L9691
	mov	r5, #0
.LVL10246:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10247:
.LBB22026:
.LBI22026:
.LBB22027:
	mov	r1, #1
	ldrb	r2, [r8, #638]	@ zero_extendqisi2
	ldrb	r3, [r8, #637]	@ zero_extendqisi2
	lsl	r2, r2, #2
	orr	r2, r2, r3, lsl r1
	ldrb	r3, [r8, #636]	@ zero_extendqisi2
	mov	r0, r5
	orr	r2, r2, r3
	ldrb	r3, [r8, #639]	@ zero_extendqisi2
	orr	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10248:
.L9691:
.LBE22027:
.LBE22026:
	cmp	r4, #0
	beq	.L9595
	ldr	r0, [fp, #3768]
	bl	C3D_BindProgram
.LVL10249:
	b	.L9595
.LVL10250:
.L9911:
.LBB22028:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10251:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawBothEyes
.LVL10252:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L9689
.LVL10253:
.L9682:
.LBE22028:
	ldrb	r3, [r8, #1624]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9684
	ldrb	r3, [r8, #1625]	@ zero_extendqisi2
	cmp	r3, #0
	moveq	r6, #3
	movne	r6, #1
	b	.L9683
.LVL10254:
.L9675:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L9676
.LVL10255:
.L9677:
	mov	r3, #0
	b	.L9678
.LVL10256:
.L9910:
.LBB22029:
	mov	r2, #1
	ldr	r0, .L9914+68
	strb	r2, [r3, #-1103]
	bl	logWarn
.LVL10257:
	b	.L9681
.LVL10258:
.L9889:
.LBE22029:
.LBE22013:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawMultiBatch
.LVL10259:
	b	.L9595
.LVL10260:
.L9908:
.LBB22030:
.LBB21885:
.LBB21804:
.LBI21804:
.LBB21805:
.LBE21805:
.LBE21804:
	mov	r3, #1
	mov	r1, #0
	mov	r2, r3
	mov	r0, r1
	str	r3, [sp, #4]
.LBB21807:
.LBB21806:
	str	r5, [sp, #272]
.LVL10261:
.LBE21806:
.LBE21807:
	bl	C3D_AlphaBlend
.LVL10262:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10263:
	b	.L9648
.L9907:
.LBB21808:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBB21809:
.LBB21810:
	mov	r2, #8
.LBE21810:
.LBE21809:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
.LBB21813:
.LBB21814:
	mov	r4, #1
.LBE21814:
.LBE21813:
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB21817:
.LBB21818:
	ldr	r1, [r6, #12]
.LBE21818:
.LBE21817:
	lsrne	r3, r3, #5
.LVL10264:
.LBB21820:
.LBI21817:
.LBB21819:
	rsb	r3, r3, #0
.LVL10265:
	bic	r1, r1, #6
	and	r3, r3, #6
.LVL10266:
	orr	r3, r1, r3
	str	r3, [r6, #12]
.LVL10267:
.LBE21819:
.LBE21820:
.LBB21821:
.LBI21821:
.LBB21822:
.LBE21822:
.LBE21821:
.LBB21824:
.LBI21813:
.LBB21815:
.LBE21815:
.LBE21824:
	ldrb	r3, [r8, #2412]	@ zero_extendqisi2
	lsl	r3, r3, r2
	orr	r3, r3, #-16777216
.LBB21825:
.LBB21826:
	str	r3, [sp, #324]
.LBE21826:
.LBE21825:
.LBB21828:
.LBB21823:
	ldr	r3, .L9914+72
	str	r3, [sp, #272]
.LBE21823:
.LBE21828:
.LBB21829:
.LBB21816:
	add	r3, sp, #280
	strh	r4, [r3]	@ movhi
.LVL10268:
.LBE21816:
.LBE21829:
.LBB21830:
.LBI21830:
.LBB21831:
.LBE21831:
.LBE21830:
.LBB21834:
.LBB21811:
	add	r3, sp, #300
	strh	r2, [r3]	@ movhi
.LBE21811:
.LBE21834:
.LBB21835:
.LBB21836:
	add	r3, sp, #320
	strh	r2, [r3]	@ movhi
.LBE21836:
.LBE21835:
.LBB21838:
.LBB21832:
	ldr	r3, .L9914+76
.LBE21832:
.LBE21838:
.LBB21839:
.LBB21840:
	add	r2, sp, #292
.LBE21840:
.LBE21839:
.LBB21842:
.LBB21833:
	str	r3, [sp, #284]
.LVL10269:
.LBE21833:
.LBE21842:
.LBB21843:
.LBI21839:
.LBB21841:
	ldr	r3, .L9914+80
	strh	r3, [r2]	@ movhi
.LVL10270:
.LBE21841:
.LBE21843:
.LBB21844:
.LBI21809:
.LBB21812:
.LBE21812:
.LBE21844:
.LBB21845:
.LBI21845:
.LBB21846:
	ldr	r3, .L9914+84
.LBE21846:
.LBE21845:
.LBB21848:
.LBB21849:
	add	r2, sp, #312
.LVL10271:
.LBE21849:
.LBE21848:
.LBB21851:
.LBB21847:
	str	r3, [sp, #304]
.LVL10272:
.LBE21847:
.LBE21851:
.LBB21852:
.LBI21848:
.LBB21850:
	ldr	r3, .L9914+88
	strh	r3, [r2]	@ movhi
.LVL10273:
.LBE21850:
.LBE21852:
.LBB21853:
.LBI21835:
.LBB21837:
.LBE21837:
.LBE21853:
.LBB21854:
.LBI21825:
.LBB21827:
.LBE21827:
.LBE21854:
.LBB21855:
.LBI21855:
.LBB21856:
	ldr	r3, .L9914+4
	str	r3, [sp, #332]
.LVL10274:
.LBE21856:
.LBE21855:
.LBB21857:
.LBI21857:
.LBB21858:
	ldr	r3, .L9914+12
	str	r3, [sp, #340]
.LVL10275:
.LBE21858:
.LBE21857:
	ldr	r3, [sp, #100]
	ldr	r0, [r3, #536]
	bl	C3D_BindProgram
.LVL10276:
	add	r3, r8, #2400
.LBB21859:
.LBB21860:
	mov	lr, #1065353216
.LBE21860:
.LBE21859:
	vldr.32	s15, [r3, #8]
.LBB21871:
.LBB21865:
	vldr.32	s13, .L9914
.LBE21865:
.LBE21871:
	vldr.32	s14, [r3, #4]
.LVL10277:
	ldr	r3, [sp, #100]
.LBB21872:
.LBB21866:
	ldr	r2, .L9914+20
.LBE21866:
.LBE21872:
	add	ip, r3, #540
	ldrsb	r3, [ip]
.LVL10278:
.LBB21873:
.LBI21859:
.LBB21867:
.LBB21861:
.LBI21861:
.LBB21862:
	ldr	r1, .L9914+16
.LBE21862:
.LBE21861:
.LBE21867:
.LBE21873:
	ldrsb	ip, [ip, #1]
.LBB21874:
.LBB21868:
.LBB21864:
.LBB21863:
	strb	r4, [r1, r3]
.LVL10279:
.LBE21863:
.LBE21864:
.LBE21868:
.LBE21874:
	mov	r0, #0
.LBB21875:
.LBB21869:
	add	r3, r2, r3, lsl #4
.LVL10280:
.LBE21869:
.LBE21875:
.LBB21876:
.LBB21877:
.LBB21878:
.LBB21879:
	strb	r4, [r1, ip]
.LBE21879:
.LBE21878:
	add	ip, r2, ip, lsl #4
.LBE21877:
.LBE21876:
	mov	r1, r6
.LBB21883:
.LBB21870:
	vstr.32	s14, [r3, #4]
	vstr.32	s13, [r3]
	str	lr, [r3, #12]	@ float
	str	lr, [r3, #8]	@ float
.LVL10281:
.LBE21870:
.LBE21883:
.LBB21884:
.LBI21876:
.LBB21882:
.LBB21881:
.LBI21878:
.LBB21880:
.LBE21880:
.LBE21881:
	vstr.32	s15, [ip, #4]
	vstr.32	s13, [ip]
	str	lr, [ip, #12]	@ float
	str	lr, [ip, #8]	@ float
.LVL10282:
.LBE21882:
.LBE21884:
	bl	C3D_TexBind
.LVL10283:
	mov	r1, r6
	mov	r0, r4
	bl	C3D_TexBind
.LVL10284:
	mov	r1, r6
	mov	r0, #2
	bl	C3D_TexBind
.LVL10285:
	b	.L9648
.LVL10286:
.L9906:
.LBE21808:
.LBE21885:
.LBE22030:
.LBB22031:
.LBB21757:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10287:
	b	.L9631
.LVL10288:
.L9909:
.LBE21757:
.LBE22031:
.LBB22032:
.LBB22006:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10289:
	b	.L9641
.LVL10290:
.L9699:
.LBE22006:
.LBE22032:
.LBB22033:
.LBB21701:
	mov	r1, #0
	b	.L9551
.LVL10291:
.L9579:
.LBB21696:
.LBB21691:
.LBB21685:
.LBB21678:
	ldr	r3, .L9914+92
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
	b	.L9577
.L9915:
	.align	2
.L9914:
	.word	0
	.word	983055
	.word	196612
	.word	65537
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	917571
	.word	__C3D_Context
	.word	131074
	.word	196835
	.word	65541
	.word	16711935
	.word	131076
	.word	983042
	.word	196611
	.word	6226015
	.word	.LANCHOR11
	.word	.LC282
	.word	196836
	.word	-16776961
	.word	4069
	.word	-65536
	.word	4067
	.word	.LC277
.LBE21678:
.LBE21685:
.LBE21691:
.LBE21696:
.LBE21701:
.LBE22033:
.LFE437:
	.size	flushBatch, .-flushBatch
presentBottom:
.LVL18765:
.LFB1048:
	@ args = 0, pretend = 0, frame = 72
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10}
	add	r5, r0, #12288
	ldr	r10, [r5, #440]
	sub	sp, sp, #84
	cmp	r10, #0
	beq	.L17892
	ldrb	r4, [r5, #3560]	@ zero_extendqisi2
	cmp	r4, #0
	beq	.L18012
.LVL18766:
.L17892:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL18767:
.L18012:
	str	r2, [sp, #8]
.LBB32148:
.LBB32149:
	ldrb	r2, [r5, #3204]	@ zero_extendqisi2
.LVL18768:
	mov	r9, r1
	cmp	r2, #0
	mov	r6, r0
.LBE32149:
.LBE32148:
.LVL18769:
.LBB32198:
.LBI32148:
.LBB32192:
	beq	.L17894
.LVL18770:
	ldr	r0, [r5, #3324]
.LVL18771:
	cmp	r0, #0
	strbeq	r0, [r5, #3204]
	beq	.L17894
	ldr	fp, [r0, #-16]
.LVL18772:
.LBE32192:
.LBE32198:
	vldr.32	s7, [r1, #4]	@ int
.LBB32199:
.LBB32193:
.LBB32150:
	cmp	fp, #0
.LBE32150:
.LBE32193:
.LBE32199:
	vldr.32	s6, [r1, #8]	@ int
.LBB32200:
.LBB32194:
	strb	r4, [r5, #3204]
.LBB32152:
.LVL18773:
	ble	.L17894
.LBE32152:
	vldr.32	s11, .L18020
	vldr.32	s18, .L18020+4
	vmov.f32	s8, s11
	vmov.f32	s10, s18
	add	r0, r0, #20
	add	r8, sp, #64
	add	r7, sp, #48
.LVL18774:
.L17896:
.LBB32153:
.LBB32151:
	add	r1, r0, #16
	stm	sp, {r7, r8}
	add	r3, sp, #44
	add	r2, sp, #40
	bl	recOpBounds
.LVL18775:
	vldr.32	s12, [sp, #40]
.LVL18776:
	vldr.32	s13, [sp, #44]
	vcmpe.f32	s12, s10
	vldr.32	s14, [sp, #48]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s18
	vldr.32	s15, [sp, #64]
	vmovle.f32	s10, s12
.LVL18777:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s8, s14
	vmovle.f32	s18, s13
.LVL18778:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s15
	vmovle.f32	s8, s14
.LVL18779:
	vmrs	APSR_nzcv, FPSCR
.LBE32151:
	add	r4, r4, #1
.LVL18780:
	vmovle.f32	s11, s15
.LVL18781:
	cmp	fp, r4
	add	r0, r0, #72
	bne	.L17896
.LBE32153:
.LVL18782:
	vldr.32	s13, .L18020+8
	vcmpe.f32	s10, #0
	vcvt.f32.s32	s15, s7
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s18, s13
	vcvt.f32.s32	s14, s6
	vmovle.f32	s10, s13
.LVL18783:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s8
	vmovle.f32	s18, s13
.LVL18784:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s11
	vmovle.f32	s8, s15
.LVL18785:
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s11, s14
.LVL18786:
	vcmpe.f32	s18, s11
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s10, s8
	movge	r2, #1
	movlt	r2, #0
	vmrs	APSR_nzcv, FPSCR
	orrge	r2, r2, #1
	cmp	r2, #0
	bne	.L17894
.LVL18787:
	vsub.f32	s14, s8, s10
	vldr.32	s13, .L18020+12
	vcmpe.f32	s14, s13
	vmrs	APSR_nzcv, FPSCR
	ble	.L18005
	vldr.32	s13, .L18020+44
	vdiv.f32	s16, s13, s14
.LVL18788:
.L17904:
	vsub.f32	s11, s11, s18
.LVL18789:
	vldr.32	s14, .L18020+48
	vmul.f32	s13, s11, s16
	vcmpe.f32	s13, s14
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s19, s13
	vdivgt.f32	s16, s14, s11
.LVL18790:
	vmulgt.f32	s19, s11, s16
.L17906:
	vldr.32	s13, .L18020+44
	vmov.f32	s0, s13
	vldr.32	s14, .L18020+40
	vmls.f32	s0, s15, s16
	vmul.f32	s0, s0, s14
	vstr.32	s8, [sp, #12]	@ int
	vstr.32	s10, [sp, #8]	@ int
.LVL18791:
	vstr.32	s13, [sp, #16]	@ int
	bl	floorf
.LVL18792:
	vldr.32	s10, [sp, #8]	@ int
	vmul.f32	s14, s10, s16
	vadd.f32	s15, s0, s14
	vcmpe.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s17, s0
.LVL18793:
	vldr.32	s8, [sp, #12]	@ int
	bmi	.L17908
	vmov.f32	s15, s0
	vldr.32	s13, [sp, #16]	@ int
	vmla.f32	s15, s8, s16
	vcmpe.f32	s15, s13
	vmrs	APSR_nzcv, FPSCR
	bgt	.L17908
.LVL18794:
.L17909:
	vmul.f32	s0, s18, s16
	bl	floorf
.LVL18795:
	ldrb	r9, [r5, #3480]	@ zero_extendqisi2
.LVL18796:
	vmov.f32	s18, s0
.LVL18797:
	cmp	r9, #0
	vldr.32	s15, .L18020+48
	bne	.L18013
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L18020+40
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL18798:
.LBB32154:
.LBB32155:
	mov	r2, #1
	mov	r3, #2
.LBE32155:
.LBE32154:
	add	r1, r5, #3488
	vstr.32	s0, [r1]
.LBB32158:
.LBB32156:
	mov	r0, r6
	strb	r2, [r5, #3480]
	strb	r9, [r5, #2932]
	strb	r3, [r5, #2956]
.LBE32156:
.LBE32158:
	vsub.f32	s18, s0, s18
.LVL18799:
.LBB32159:
.LBI32154:
.LBB32157:
	bl	applyBottomBacklight
.LVL18800:
.LBE32157:
.LBE32159:
	ldr	r10, [r5, #440]
.L17953:
	ldr	r2, [r5, #3500]
	sub	r1, r2, #1
	cmp	r1, #59
	bhi	.L17913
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
.L17913:
	mov	r2, #18
	mov	r3, #0
	str	r2, [r5, #3484]
	ldr	r2, [r5, #3492]
	str	r3, [r5, #3500]
	add	r2, r2, #1
	str	r2, [r5, #3492]
.LVL18801:
.LBB32160:
.LBI32160:
.LBB32161:
	mov	r1, #3
	mov	r2, #255
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL18802:
.LBE32161:
.LBE32160:
.LBB32162:
.LBI32162:
.LBB32163:
	add	r3, r6, #16384
	str	r3, [sp, #8]
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L17915
.LVL18803:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18804:
.L17915:
.LBE32163:
.LBE32162:
	mov	r0, r6
	bl	copyState
.LVL18805:
	mov	r0, r6
	bl	screenProjection
.LVL18806:
	mov	r9, #1
	mov	r3, #7
	mov	r1, #0
	mov	r2, #6
	mov	r0, r1
	str	r3, [sp, #4]
	str	r9, [sp]
	bl	C3D_AlphaBlend
.LVL18807:
	mov	r1, #0
	mov	r10, r1
.LBB32164:
	mov	fp, r10
.LVL18808:
.LBE32164:
	add	r3, r6, #20480
	ldrb	ip, [r3, #1616]	@ zero_extendqisi2
	add	r2, r6, #24576
	add	r0, r6, #28672
	str	ip, [sp, #24]
.LVL18809:
	ldrb	ip, [r2, #1464]	@ zero_extendqisi2
	strb	r1, [r3, #1616]
	strb	r1, [r2, #1464]
	str	r1, [r0, #544]
	ldr	r1, [sp, #8]
	str	ip, [sp, #28]
.LVL18810:
	strb	r9, [r1, #3416]
.LBB32180:
.LVL18811:
	str	r3, [sp, #32]
	str	r2, [sp, #36]
.LVL18812:
.L17927:
.LBB32165:
	mov	r0, r7
	mov	r1, r8
	ldr	r2, [r5, #3324]
	add	r9, r2, r10
.LVL18813:
.LBB32166:
	add	r3, r9, #20
	add	ip, r9, #36
.LVL18814:
.L17916:
	vldmia.32	r3!, {s15}
	vmov.f32	s14, s17
	vldr.32	s13, [r3, #12]
	vmla.f32	s14, s16, s15
	vmov.f32	s15, s18
	vmla.f32	s15, s16, s13
	cmp	r3, ip
	vstmia.32	r0!, {s14}
	vstmia.32	r1!, {s15}
	bne	.L17916
.LBE32166:
.LVL18815:
.LBB32167:
.LBI32167:
.LBB32168:
	vldr.32	s14, [r9, #20]
	vldr.32	s15, [r9, #32]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17917
	vldr.32	s14, [r9, #24]
	vldr.32	s15, [r9, #28]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17917
	vldr.32	s14, [r9, #36]
	vldr.32	s15, [r9, #40]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17917
	vldr.32	s14, [r9, #44]
	vldr.32	s15, [r9, #48]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L17917
.LVL18816:
.LBE32168:
.LBE32167:
.LBB32169:
	vldr.32	s14, [sp, #64]
	vldr.32	s15, [sp, #52]
	vldr.32	s13, [sp, #76]
	vldr.32	s0, [sp, #48]
	vsub.f32	s20, s13, s14
	vsub.f32	s19, s15, s0
.LVL18817:
	vstr.32	s14, [sp, #12]	@ int
	bl	roundf
.LVL18818:
	vstr.32	s0, [sp, #20]	@ int
.LVL18819:
	vldr.32	s0, [sp, #12]
	bl	roundf
.LVL18820:
	vstr.32	s0, [sp, #16]	@ int
.LVL18821:
	vmov.f32	s0, s19
	bl	roundf
.LVL18822:
	vmov.f32	s15, s0
	vsub.f32	s13, s19, s15
	vldr.32	s21, .L18020+16
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s15, s19
	vmov.f32	s0, s20
	vstr.32	s15, [sp, #12]	@ int
.LVL18823:
	bl	roundf
.LVL18824:
	vsub.f32	s13, s20, s0
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s12, [sp, #20]	@ int
	vldr.32	s14, [sp, #16]	@ int
	vldr.32	s15, [sp, #12]	@ int
	vmovle.f32	s0, s20
.LVL18825:
	vadd.f32	s15, s12, s15
	vstr.32	s14, [sp, #68]
	vstr.32	s14, [sp, #64]
	vadd.f32	s14, s14, s0
	vstr.32	s12, [sp, #60]
	b	.L18021
.L18022:
	.align	2
.L18020:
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
.L18021:
	vstr.32	s12, [sp, #48]
	vstr.32	s15, [sp, #56]
	vstr.32	s15, [sp, #52]
	vstr.32	s14, [sp, #76]
	vstr.32	s14, [sp, #72]
.LVL18826:
.L17917:
.LBE32169:
	ldr	r1, [r9]
	cmp	r1, #-2147483648
	beq	.L18014
.LVL18827:
.LBB32170:
.LBI32170:
.LBB32171:
.LBE32171:
.LBE32170:
	ldr	r3, .L18020+20
.LBB32173:
.LBB32172:
	sub	r0, r1, #-2147483647
.LBE32172:
.LBE32173:
	cmp	r0, r3
	bls	.L18015
	cmp	r1, #0
	blt	.L17923
	add	r0, r6, #728
	bl	CtrTextures_acquire
.LVL18828:
	mov	r1, r0
.LVL18829:
.L17924:
	cmp	r1, #0
	beq	.L17921
	vldr.32	s15, [sp, #48]
	vldr.32	s14, [sp, #52]
	vsub.f32	s14, s14, s15
	vldr.32	s2, [r9, #12]
	vcmp.f32	s14, #0
	vldr.32	s0, [r9, #4]
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s15, s2, s0
	vdivne.f32	s15, s15, s14
.LVL18830:
	vldr.32	s14, .L18020+24
	vabs.f32	s15, s15
.LVL18831:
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
.LVL18832:
	cmp	r0, r3
	beq	.L17926
	mov	r0, r6
	str	r1, [sp, #12]
	str	r3, [sp, #16]
	bl	flushBatch
.LVL18833:
	ldr	r2, [sp, #8]
	ldr	r3, [sp, #16]
	ldr	r1, [sp, #12]
	strb	r3, [r2, #3416]
	vldr.32	s0, [r9, #4]
	vldr.32	s2, [r9, #12]
.LVL18834:
.L17926:
	add	r2, r9, #52
	vldr.32	s3, [r9, #16]
	vldr.32	s1, [r9, #8]
	mov	r3, r8
	str	r2, [sp]
	mov	r0, r6
	mov	r2, r7
	bl	emitPageTiles
.LVL18835:
.L17921:
.LBE32165:
	add	fp, fp, #1
.LVL18836:
	cmp	r4, fp
	add	r10, r10, #72
	bne	.L17927
.LBE32180:
	ldr	r3, [sp, #32]
	ldr	r2, [sp, #36]
	mov	r0, r6
	str	r3, [sp, #16]
	str	r2, [sp, #12]
	bl	flushBatch
.LVL18837:
	mov	r1, #0
	ldr	r3, [sp, #8]
	ldr	r2, [sp, #24]
	strb	r1, [r3, #3416]
	ldr	r3, [sp, #16]
	strb	r2, [r3, #1616]
	ldr	r3, [sp, #28]
	ldr	r2, [sp, #12]
	strb	r3, [r2, #1464]
.LBE32194:
.LBE32200:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
.LVL18838:
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL18839:
.L17894:
.LBB32201:
.LBB32195:
	ldr	r2, [r5, #3500]
	cmp	r2, #60
	addle	r2, r2, #1
	strle	r2, [r5, #3500]
	ldrb	r2, [r5, #3480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17899
	ldrb	r2, [r5, #469]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17900
	add	r0, r6, #15232
	ldr	r1, [r6, #112]
	add	r0, r0, #32
	bl	CtrDlglinger_noHold
.LVL18840:
	cmp	r0, #0
	beq	.L18010
	ldr	r3, [r5, #3484]
	sub	r3, r3, #1
	cmp	r3, #0
	str	r3, [r5, #3484]
	ldrgt	r3, [r5, #3496]
	addgt	r3, r3, #1
	strgt	r3, [r5, #3496]
.LVL18841:
	bgt	.L17892
.LVL18842:
.L18010:
.LBB32181:
.LBB32182:
	ldr	r10, [r5, #440]
.L17900:
.LBE32182:
.LBE32181:
.LVL18843:
.LBB32190:
.LBI32181:
.LBB32189:
	mov	r3, #0
.LBB32183:
.LBB32184:
	mov	r2, #255
.LBE32184:
.LBE32183:
	strb	r3, [r5, #3480]
	strb	r3, [r5, #2932]
	strb	r3, [r5, #2956]
.LVL18844:
.LBB32186:
.LBI32183:
.LBB32185:
	mov	r1, #3
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL18845:
.LBE32185:
.LBE32186:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	sub	r3, r3, #1
	cmp	r3, #1
	bhi	.L17903
.LVL18846:
.LBB32187:
.LBI32187:
.LBB32188:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L17903
.LVL18847:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18848:
.L17903:
.LBE32188:
.LBE32187:
	mov	r0, r6
	bl	applyBottomBacklight
.LVL18849:
.LBE32189:
.LBE32190:
.L17899:
.LBE32195:
.LBE32201:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L17892
.LBB32202:
.LBB32203:
	ldrb	r3, [r5, #2501]	@ zero_extendqisi2
.LBE32203:
.LBE32202:
	ldrb	r8, [r5, #2932]	@ zero_extendqisi2
.LVL18850:
.LBB32212:
.LBI32202:
.LBB32204:
	cmp	r3, #0
	beq	.L18016
	ldrb	r3, [r5, #2520]	@ zero_extendqisi2
.LBE32204:
.LBE32212:
	ldr	r7, [r9, #4]
.LBB32213:
.LBB32205:
	cmp	r3, #0
	add	r3, r6, #14784
.LBE32205:
.LBE32213:
	ldr	r4, [r9, #8]
.LBB32214:
.LBB32206:
	add	fp, r3, #8
.LVL18851:
	bne	.L18017
	cmp	r8, #0
	beq	.L17933
	add	r2, r6, #20480
	ldr	r2, [r2, #348]
	ldr	r1, [r5, #2952]
	sub	r2, r2, r1
	cmp	r2, #600
	bcc	.L17934
.L17933:
	vldr.32	s16, [r3, #8]
.LVL18852:
.L17932:
	vldr.32	s14, .L18020+28
	vldr.32	s11, [fp, #12]
	vldr.32	s17, [fp, #8]
	vldr.32	s15, .L18020+32
	vsub.f32	s13, s14, s16
	vldr.32	s12, [fp, #4]
	vadd.f32	s17, s17, s14
	vadd.f32	s15, s11, s15
	vadd.f32	s13, s13, s17
	vsub.f32	s15, s15, s12
	vldr.32	s1, .L18020+48
	vldr.32	s0, .L18020+44
	vsub.f32	s10, s12, s14
	vdiv.f32	s0, s0, s13
	vdiv.f32	s1, s1, s15
	vsub.f32	s16, s16, s14
.LVL18853:
	vstr.32	s10, [sp, #12]	@ int
.LVL18854:
	vadd.f32	s18, s11, s14
.LVL18855:
	bl	fminf
.LVL18856:
	vldr.32	s14, .L18020+36
.LVL18857:
	vcmpe.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s10, [sp, #12]	@ int
	bgt	.L17935
	vldr.32	s14, .L18020+40
	vcmpe.f32	s14, s0
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s14, s0
.L17935:
.LVL18858:
	cmp	r8, #0
	beq	.L18011
.LVL18859:
	add	r3, r5, #2928
	vldr.32	s15, [r3, #12]
	vcmpe.f32	s17, s15
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18011
	add	r10, r6, #15232
	vldr.32	s6, .L18020+44
	vldr.32	s7, [r10, #4]
	vdiv.f32	s12, s6, s7
	vadd.f32	s9, s12, s15
	vcmpe.f32	s16, s9
	vmrs	APSR_nzcv, FPSCR
	bgt	.L17936
	vldr.32	s13, [r10]
	vcmpe.f32	s18, s13
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17936
	vldr.32	s5, .L18020+48
	vdiv.f32	s11, s5, s7
	vadd.f32	s8, s11, s13
	vcmpe.f32	s10, s8
	vmrs	APSR_nzcv, FPSCR
	bgt	.L17936
.LVL18860:
	vcmpe.f32	s7, s14
	vmrs	APSR_nzcv, FPSCR
	ble	.L17938
	vdiv.f32	s12, s6, s14
	vdiv.f32	s11, s5, s14
	vstr.32	s14, [r10, #4]
.LVL18861:
	vadd.f32	s9, s15, s12
	vadd.f32	s8, s13, s11
.LVL18862:
.L17938:
	vcmpe.f32	s17, s9
	mov	r3, #45
	vmrs	APSR_nzcv, FPSCR
	str	r3, [r5, #2936]
.LVL18863:
	vsubgt.f32	s15, s17, s12
	addgt	r3, r5, #2928
	vstrgt.32	s15, [r3, #12]
.L17939:
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	addmi	r3, r5, #2928
	vmovmi.f32	s15, s16
	vstrmi.32	s16, [r3, #12]
.L17941:
	vcmpe.f32	s18, s8
	vmrs	APSR_nzcv, FPSCR
	vsubgt.f32	s13, s18, s11
	vstrgt.32	s13, [r10]
.LVL18864:
.L17943:
	vcmpe.f32	s10, s13
	vmrs	APSR_nzcv, FPSCR
	vstrmi.32	s10, [r10]
	vmovmi.f32	s13, s10
.L17945:
	vmov	s14, r7	@ int
.LVL18865:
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
.LVL18866:
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17959
	bl	floorf
.LVL18867:
	vmov.f32	s17, s0
.LVL18868:
.L17947:
	vcmpe.f32	s16, #0
	vmrs	APSR_nzcv, FPSCR
	bmi	.L17960
	vmov.f32	s0, s16
	bl	floorf
.LVL18869:
.L17948:
.LBE32206:
.LBE32214:
.LBB32215:
.LBB32216:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
.LBE32216:
.LBE32215:
.LBB32219:
.LBB32207:
	add	r3, r5, #2928
	vstr.32	s17, [r3, #12]
	vstr.32	s0, [r10]
.LBE32207:
.LBE32219:
.LVL18870:
.LBB32220:
.LBI32215:
.LBB32217:
	beq	.L17950
.LVL18871:
.L17949:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18872:
.L17950:
.LBE32217:
.LBE32220:
	mov	r3, #0
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	cmp	r1, #0
	orrle	r8, r8, #1
.LVL18873:
	cmp	r8, #0
	beq	.L17892
.L17954:
	mov	r3, #1
	add	r2, r6, #15232
	lsl	r3, r3, r1
	vldr.32	s14, [r2, #4]
	vldr.32	s13, .L18023
	vmov	s15, r3	@ int
	vcmpe.f32	s14, s13
	vcvt.f32.s32	s15, s15
.LVL18874:
	add	r5, r5, #2928
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s14, s15, s14
.LVL18875:
	vldr.32	s0, [r5, #12]
	vldr.32	s5, .L18023+4
	vldr.32	s1, [r2]
	vldr.32	s3, .L18023+8
	vldr.32	s2, .L18023+12
	ldr	r2, .L18023+28
.LVL18876:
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
.LVL18877:
	b	.L17892
.LVL18878:
.L17908:
.LBB32221:
.LBB32196:
	vsub.f32	s10, s10, s8
	vldr.32	s15, .L18023+12
	vldr.32	s13, .L18023+16
	vmla.f32	s15, s10, s16
	vnmls.f32	s14, s15, s13
	vmov.f32	s0, s14
.LVL18879:
	bl	floorf
.LVL18880:
	vmov.f32	s17, s0
.LVL18881:
	b	.L17909
.LVL18882:
.L18015:
.LBB32191:
.LBB32179:
.LBB32174:
	ldr	r3, .L18023+32
	ldrb	r3, [r3, #993]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L17921
	mov	r3, #1
	ldr	r2, .L18023+32
	ldr	r0, .L18023+36
	strb	r3, [r2, #993]
	bl	logWarn
.LVL18883:
	b	.L17921
.L17923:
.LBE32174:
	sxth	r1, r1
	mov	r0, r6
	bl	surfaceSpritePage
.LVL18884:
	mov	r1, r0
	b	.L17924
.L18014:
.LVL18885:
.LBB32175:
.LBI32175:
.LBB32176:
	vldr.32	s3, .L18023+16
.LBE32176:
.LBE32175:
	add	r2, r9, #52
.LVL18886:
.LBB32178:
.LBB32177:
	add	r1, r6, #15808
	str	r2, [sp]
	mov	r3, r8
	mov	r2, r7
.LVL18887:
	mov	r0, r6
	vmov.f32	s2, s3
	vmov.f32	s1, s3
	vmov.f32	s0, s3
	add	r1, r1, #56
	bl	emitQuad
.LVL18888:
.LBE32177:
.LBE32178:
	b	.L17921
.LVL18889:
.L18013:
.LBE32179:
.LBE32191:
	add	r9, r5, #3488
	vldr.32	s14, [r9]
	vadd.f32	s13, s14, s19
	vcmpe.f32	s13, s15
	vmrs	APSR_nzcv, FPSCR
	ble	.L18018
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L18023+16
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL18890:
	vstr.32	s0, [r9]
	vsub.f32	s18, s0, s18
.LVL18891:
	b	.L17953
.LVL18892:
.L18005:
	vldr.32	s16, .L18023+16
	b	.L17904
.LVL18893:
.L18017:
.LBE32196:
.LBE32221:
.LBB32222:
.LBB32208:
	add	fp, r3, #28
.LVL18894:
	add	r3, r6, #20480
	ldr	r3, [r3, #348]
	str	r3, [r5, #2952]
	add	r3, r5, #2512
	vldr.32	s16, [r3, #12]
	b	.L17932
.LVL18895:
.L18018:
.LBE32208:
.LBE32222:
.LBB32223:
.LBB32197:
	vsub.f32	s18, s14, s0
.LVL18896:
	b	.L17953
.LVL18897:
.L18011:
	add	r10, r6, #15232
.L17936:
.LVL18898:
.LBE32197:
.LBE32223:
.LBB32224:
.LBB32209:
	mov	r3, #1
	vldr.32	s11, .L18023+12
	vldr.32	s15, .L18023+8
	strb	r3, [r5, #2932]
	vstr.32	s14, [r10, #4]
	vldr.32	s13, .L18023+20
	vdiv.f32	s12, s11, s14
	vdiv.f32	s11, s15, s14
	vldr.32	s15, [fp]
	vsub.f32	s15, s15, s13
	add	r3, r5, #2928
	vstr.32	s15, [r3, #12]
	vldr.32	s8, .L18023+24
	vldr.32	s13, [fp, #4]
	vsub.f32	s13, s13, s8
	vadd.f32	s9, s15, s12
	vstr.32	s13, [r10]
	vadd.f32	s8, s13, s11
	b	.L17938
.LVL18899:
.L18016:
	cmp	r8, #0
	beq	.L17929
	ldr	r2, [r5, #2936]
	sub	r2, r2, #1
	cmp	r2, #0
	str	r2, [r5, #2936]
.LVL18900:
	strble	r3, [r5, #2932]
	ble	.L17929
.L17930:
.LVL18901:
.LBE32209:
.LBE32224:
.LBB32225:
.LBB32218:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L17949
.LVL18902:
.LBE32218:
.LBE32225:
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	b	.L17954
.LVL18903:
.L17929:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
	cmp	r3, #1
	bls	.L18019
	ldr	r3, [r5, #2968]
	add	r3, r3, #1
	str	r3, [r5, #2968]
	b	.L17892
.LVL18904:
.L17960:
.LBB32226:
.LBB32210:
	vldr.32	s0, .L18023+4
	b	.L17948
.LVL18905:
.L17959:
	vldr.32	s17, .L18023+4
.LVL18906:
	b	.L17947
.LVL18907:
.L18019:
.LBE32210:
.LBE32226:
.LBB32227:
.LBI32227:
.LBB32228:
	add	r2, r6, #16384
	ldrb	r2, [r2, #3580]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17952
.LVL18908:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18909:
.LBE32228:
.LBE32227:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
.LVL18910:
.L17952:
	ldr	r2, [r5, #2964]
	add	r3, r3, #1
	add	r2, r2, #1
	strb	r3, [r5, #2956]
	str	r2, [r5, #2964]
	b	.L17892
.LVL18911:
.L17934:
.LBB32229:
.LBB32211:
	mov	r3, #45
	str	r3, [r5, #2936]
	b	.L17930
.L18024:
	.align	2
.L18023:
	.word	1065353216
	.word	0
	.word	1131413504
	.word	1134559232
	.word	1056964608
	.word	1113587712
	.word	1105199104
	.word	.LANCHOR4+1200
	.word	.LANCHOR25
	.word	.LC443
.LBE32211:
.LBE32229:
.LFE1048:
	.size	presentBottom, .-presentBottom
@@ dp helper
emitQuad:
.LVL17363:
.LFB481:
	@ args = 4, pretend = 0, frame = 0
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL17364:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL17365:
	sub	sp, sp, #8
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #48]
	beq	.L17113
.LVL17366:
.L17095:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L17097
	mov	r0, r5
.LVL17367:
	bl	transparentDrawIsNoop
.LVL17368:
	cmp	r0, #0
	bne	.L17094
.L17097:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L17098
	mov	r0, r5
	bl	recordingSurface
.LVL17369:
	cmp	r0, #0
	beq	.L17100
.LBB30091:
	ldr	r3, .L17117+12
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17114
.LVL17370:
.L17094:
.LBE30091:
	add	sp, sp, #8
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17371:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17372:
.L17098:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL17373:
	cmp	r0, #0
	bne	.L17094
	mov	r0, r5
	bl	recordingSurface
.LVL17374:
	subs	r1, r0, #0
	beq	.L17100
	vldr.32	s3, .L17117
.LVL17375:
	mov	r3, r7
	mov	r0, r5
.LVL17376:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL17377:
	vmov.f32	s1, s3
.LVL17378:
	vmov.f32	s0, s3
.LVL17379:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL17380:
	b	.L17094
.LVL17381:
.L17100:
	vldr.32	s15, .L17117+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L17115
.L17101:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL17382:
	mov	r2, #6
	bl	reserveBatch
.LVL17383:
	cmp	r0, #0
	beq	.L17094
	add	r5, r5, #12288
.LVL17384:
	ldr	r3, [r5, #584]	@ float
.LVL17385:
	ldr	ip, [r7]	@ float
	ldr	r2, [r6]	@ float
.LVL17386:
	ldr	r1, [r4]	@ unaligned
.LVL17387:
.LBB30092:
.LBI30092:
.LBB30093:
	vstr.32	s18, [r0, #12]
.LVL17388:
	vstr.32	s16, [r0, #16]
	str	r1, [r0, #20]
	str	ip, [r0]	@ float
	str	r2, [r0, #4]	@ float
	str	r3, [r0, #8]	@ float
.LVL17389:
.LBE30093:
.LBE30092:
	ldr	ip, [r7, #4]	@ float
	ldr	r2, [r6, #4]	@ float
.LVL17390:
	ldr	lr, [r4, #4]	@ unaligned
.LVL17391:
.LBB30094:
.LBI30094:
.LBB30095:
	vstr.32	s19, [r0, #36]
.LVL17392:
	vstr.32	s16, [r0, #40]
	str	lr, [r0, #44]
	str	r3, [r0, #32]	@ float
	str	ip, [r0, #24]	@ float
	str	r2, [r0, #28]	@ float
.LVL17393:
.LBE30095:
.LBE30094:
	ldr	ip, [r6, #8]	@ float
.LVL17394:
	ldr	lr, [r7, #8]	@ float
.LVL17395:
	ldr	r2, [r4, #8]	@ unaligned
.LVL17396:
.LBB30096:
.LBI30096:
.LBB30097:
	vstr.32	s19, [r0, #60]
.LVL17397:
	vstr.32	s17, [r0, #64]
	str	r2, [r0, #68]
.LBE30097:
.LBE30096:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL17398:
.LBB30099:
.LBB30098:
	str	r3, [r0, #56]	@ float
	str	lr, [r0, #48]	@ float
	str	ip, [r0, #52]	@ float
.LVL17399:
.LBE30098:
.LBE30099:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L17116
	ldr	lr, [r6]	@ float
.LVL17400:
	ldr	r4, [r7]	@ float
.LVL17401:
.LBB30100:
.LBI30100:
.LBB30101:
	vstr.32	s18, [r0, #84]
	vstr.32	s16, [r0, #88]
	str	r1, [r0, #92]
	str	r3, [r0, #80]	@ float
	str	r4, [r0, #72]	@ float
	str	lr, [r0, #76]	@ float
.LVL17402:
.LBE30101:
.LBE30100:
	ldr	r1, [r6, #8]	@ float
.LVL17403:
	ldr	lr, [r7, #8]	@ float
.LVL17404:
.LBB30102:
.LBI30102:
.LBB30103:
	vstr.32	s19, [r0, #108]
	vstr.32	s17, [r0, #112]
	str	r2, [r0, #116]
	str	r3, [r0, #104]	@ float
	str	lr, [r0, #96]	@ float
	str	r1, [r0, #100]	@ float
.LVL17405:
.LBE30103:
.LBE30102:
	ldr	r1, [r7, #12]	@ float
	ldr	r2, [r6, #12]	@ float
.LVL17406:
.LBB30104:
.LBI30104:
.LBB30105:
	vstr.32	s18, [r0, #132]
.LVL17407:
	vstr.32	s17, [r0, #136]
	str	r3, [r0, #128]	@ float
	str	ip, [r0, #140]
	str	r1, [r0, #120]	@ float
	str	r2, [r0, #124]	@ float
.LVL17408:
.LBE30105:
.LBE30104:
	add	sp, sp, #8
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17409:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17410:
.L17113:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17095
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17095
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL17411:
	cmp	r1, #0
	bne	.L17095
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL17412:
	b	.L17094
.LVL17413:
.L17115:
	vldr.32	s15, .L17117+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L17101
.LVL17414:
.L17116:
	ldr	r1, [r7, #12]	@ float
	ldr	r2, [r6, #12]	@ float
.LVL17415:
.LBB30106:
.LBI30106:
.LBB30107:
	vstr.32	s18, [r0, #84]
.LVL17416:
	vstr.32	s17, [r0, #88]
	str	r3, [r0, #80]	@ float
	str	ip, [r0, #92]
	str	r1, [r0, #72]	@ float
	str	r2, [r0, #76]	@ float
.LVL17417:
.LBE30107:
.LBE30106:
	b	.L17094
.LVL17418:
.L17114:
.LBB30108:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L17117+16
.LVL17419:
	strb	r2, [r3]
.LBE30108:
	add	sp, sp, #8
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL17420:
.LBB30109:
	b	logWarn
.LVL17421:
.L17118:
	.align	2
.L17117:
	.word	0
	.word	981467136
	.word	1065353216
	.word	logged_.26
	.word	.LC439
.LBE30109:
.LFE481:
	.size	emitQuad, .-emitQuad
flushBatch:
.LVL10253:
.LFB437:
	@ args = 0, pretend = 0, frame = 368
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10, d11}
	add	fp, r0, #12288
	ldr	r3, [fp, #3608]
	sub	sp, sp, #436
	str	r3, [sp, #104]
	ldrb	r3, [fp, #3832]	@ zero_extendqisi2
	mov	r10, r0
	cmp	r3, #0
	ldr	r5, [fp, #3604]
	ldr	r7, [fp, #3644]
	bne	.L10549
.LVL10254:
.L10187:
	ldr	r3, [sp, #104]
	subs	r3, r5, r3
.LVL10255:
	str	r3, [sp, #64]
	beq	.L10217
	cmp	r7, #0
	beq	.L10217
	add	r2, r10, #28672
	ldrb	r3, [r2, #936]	@ zero_extendqisi2
.LVL10256:
	str	r2, [sp, #100]
	cmp	r3, #0
	beq	.L10220
	add	r8, r10, #20480
	ldr	r2, [r2, #932]
	ldr	r3, [r8, #348]
	cmp	r2, r3
	beq	.L10550
.L10220:
	ldr	r3, .L10584+12
	ldr	r3, [r3]
	cmp	r3, #0
	beq	.L10256
	ldr	r4, .L10584+16
	ldr	r5, .L10584+20
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	add	r9, r10, #16384
	bls	.L10257
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10258
.L10256:
.LBB21248:
	ldr	r3, .L10584+24
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10551
.L10259:
.LBE21248:
.LBB21249:
.LBB21250:
	mov	r2, #0
	mov	r3, #1
.LBE21250:
.LBE21249:
	ldr	r1, [fp, #3604]
.LBB21253:
.LBB21251:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
.LBE21251:
.LBE21253:
	str	r1, [fp, #3608]
.LVL10257:
.LBB21254:
.LBI21249:
.LBB21252:
	ldr	r1, [fp, #3644]
	cmp	r0, r2
	str	r1, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
.LBE21252:
.LBE21254:
.LBB21255:
.LBB21256:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
.LVL10258:
.L10186:
.LBE21256:
.LBE21255:
	add	sp, sp, #436
	@ sp needed
	vldm	sp!, {d8-d11}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL10259:
.L10258:
.LBB21260:
.LBI21260:
.LBB21261:
.LBB21262:
.LBI21262:
.LBB21263:
	add	r3, r10, #20480
	ldr	r1, [r3, #356]
	ldr	r2, [r3, #348]
	cmp	r1, r2
.LVL10260:
	ldreq	r6, [r3, #352]
	movne	r6, #9
	addeq	r6, r6, #9
	bl	CtrGpu_queueCapacity
.LVL10261:
.LBE21263:
.LBE21262:
	cmp	r0, r6
	bcs	.L10552
.L10262:
.LBB21264:
	ldr	r3, .L10584+28
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10553
.L10266:
.LBE21264:
.LVL10262:
.LBB21265:
.LBI21265:
.LBB21266:
	mov	r0, r10
	add	r1, sp, #272
	bl	endFrameEarly
.LVL10263:
	mov	r0, r10
	add	r1, sp, #272
	bl	resumeFrame
.LVL10264:
.L10257:
.LBE21266:
.LBE21265:
.LBE21261:
.LBE21260:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	CtrDrawpath_batch
.LVL10265:
	cmp	r0, #0
	bne	.L10267
	ldr	r3, [sp, #100]
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10554
	add	r8, r10, #20480
	ldrb	r3, [r8, #2320]	@ zero_extendqisi2
	sub	r2, r3, #1
	cmp	r3, #4
	cmpne	r2, #1
	bls	.L10555
	mov	r0, r10
	bl	prophecyBatches
.LVL10266:
	cmp	r0, #0
	bne	.L10556
	ldrb	r3, [r8, #1639]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10557
	ldrb	r3, [r8, #2160]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10558
	ldrb	r4, [r8, #2280]	@ zero_extendqisi2
	cmp	r4, #0
	bne	.L10559
	ldrb	r5, [r8, #2401]	@ zero_extendqisi2
	cmp	r5, #0
	bne	.L10560
	ldr	r3, [fp, #3660]
	cmp	r3, #1
	bhi	.L10561
	ldr	r3, [sp, #100]
.LBB21276:
.LBB21277:
	ldr	r7, [fp, #3644]
.LBE21277:
.LBE21276:
	ldr	r3, [r3, #564]
	str	r3, [sp, #72]
	cmp	r3, #0
.LBB21551:
.LBB21552:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBE21552:
.LBE21551:
	beq	.L10327
.LVL10267:
.LBB21728:
.LBI21728:
.LBB21729:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB21730:
.LBB21731:
	ldr	r2, [r7, #12]
.LBE21731:
.LBE21730:
	lsrne	r3, r3, #5
.LVL10268:
.LBB21734:
.LBI21730:
.LBB21732:
	rsb	r3, r3, #0
.LVL10269:
	and	r3, r3, #6
.LVL10270:
	bic	r2, r2, #6
	orr	r2, r2, r3
.LBE21732:
.LBE21734:
.LBB21735:
.LBB21736:
	ldr	r1, [sp, #72]
.LBE21736:
.LBE21735:
.LBB21738:
.LBB21733:
	str	r2, [r7, #12]
.LVL10271:
.LBE21733:
.LBE21738:
.LBB21739:
.LBI21735:
.LBB21737:
	ldr	r2, [r1, #12]
	add	r4, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	add	r6, r10, #16000
	str	r5, [sp, #80]
	add	r5, r10, #16064
	str	r4, [sp, #68]
	str	r4, [sp, #76]
	str	r3, [r1, #12]
.LVL10272:
.LBE21737:
.LBE21739:
.LBB21740:
	add	r6, r6, #60
	add	r5, r5, #12
.LVL10273:
.L10330:
	mov	ip, r4
	ldr	lr, [r6, #4]!
	add	r4, r4, #20
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
	cmp	r6, r5
	str	r3, [ip]
	bne	.L10330
.LBE21740:
.LBB21741:
.LBB21742:
	mov	r3, #0
	str	r3, [sp, #288]
	mov	r3, #512
.LBE21742:
.LBE21741:
	add	r4, r10, #24576
.LBB21746:
.LBB21743:
	str	r3, [sp, #276]
.LBE21743:
.LBE21746:
	ldrb	r3, [r4, #1464]	@ zero_extendqisi2
.LBB21747:
.LBB21748:
	mov	r2, #4
.LBE21748:
.LBE21747:
	cmp	r3, #2
.LBB21751:
.LBB21752:
	ldr	r3, .L10584+32
	add	r1, sp, #272
	strh	r3, [r1]	@ movhi
.LBE21752:
.LBE21751:
.LBB21754:
.LBB21755:
	movne	r3, #3
.LBE21755:
.LBE21754:
.LBB21756:
.LBB21757:
	addeq	r1, sp, #280
	addeq	r1, r1, #2
.LBE21757:
.LBE21756:
.LBB21760:
.LBB21749:
	str	r2, [sp, #280]
.LBE21749:
.LBE21760:
.LBB21761:
.LBB21758:
	strheq	r2, [r1]	@ movhi
	add	r2, sp, #272
	strh	r3, [r2, #2]	@ movhi
.LBE21758:
.LBE21761:
.LBB21762:
.LBB21763:
	ldrb	r3, [r4, #1477]	@ zero_extendqisi2
	add	r2, r2, #2
	cmp	r3, #0
.LBE21763:
.LBE21762:
.LBB21788:
.LBB21744:
	ldr	r5, [sp, #80]
.LBE21744:
.LBE21788:
.LVL10274:
.LBB21789:
.LBI21741:
.LBB21745:
.LBE21745:
.LBE21789:
.LBB21790:
.LBI21751:
.LBB21753:
.LBE21753:
.LBE21790:
.LBB21791:
.LBI21747:
.LBB21750:
.LBE21750:
.LBE21791:
.LBB21792:
.LBI21792:
.LBB21793:
.LBE21793:
.LBE21792:
.LBB21794:
.LBI21756:
.LBB21759:
.LBE21759:
.LBE21794:
.LBB21795:
.LBI21762:
.LBB21786:
	beq	.L10332
	mov	r0, r10
	bl	palWeightNow
.LVL10275:
	mov	r3, #0
	ldr	r1, [r4, #1468]
	add	r2, r4, #1472
	cmp	r1, #255
	vstr.32	s0, [r2, #8]
	vmov.f32	s15, s0
	strb	r3, [r4, #1477]
	bhi	.L10332
.LBB21764:
.LVL10276:
.LBB21765:
.LBI21765:
.LBB21766:
	vcmp.f32	s0, #0
.LBE21766:
.LBE21765:
	mov	r3, #12
.LBB21780:
.LBB21775:
	vmrs	APSR_nzcv, FPSCR
.LBE21775:
.LBE21780:
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldrb	r3, [r3, #204]	@ zero_extendqisi2
.LBB21781:
.LBB21776:
	bls	.L10534
.LVL10277:
.LBB21767:
.LBI21767:
.LBB21768:
	vldr.32	s14, .L10584
	vcmp.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10535
	vldr.32	s13, .L10584+4
	vldr.32	s14, .L10584+8
	vmla.f32	s14, s0, s13
	vcvt.u32.f32	s14, s14
	vstr.32	s14, [sp, #80]	@ int
	ldrb	r5, [sp, #80]	@ zero_extendqisi2
.LVL10278:
.LBE21768:
.LBE21767:
.LBE21776:
.LBE21781:
	cmp	r5, r3
	beq	.L10337
.LVL10279:
.L10365:
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	ldr	r0, [r3, #208]
	ldr	r2, [r8, #348]
	add	r0, r0, #30
	cmp	r0, r2
	addhi	r0, r2, #60
	strhi	r0, [r3, #212]
	mov	r3, #12
	mla	r3, r3, r1, r10
	add	r3, r3, #25856
	str	r2, [r3, #208]
	strb	r5, [r3, #204]
.L10332:
.LBE21764:
	add	r4, r4, #1472
	vldr.32	s15, [r4, #8]
.LVL10280:
.LBE21786:
.LBE21795:
.LBB21796:
.LBI21796:
.LBB21797:
	vcmp.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	bls	.L10339
.LVL10281:
.LBB21798:
.LBI21798:
.LBB21799:
	vldr.32	s14, .L10584
	vcmp.f32	s15, s14
	vmrs	APSR_nzcv, FPSCR
	bge	.L10341
.LVL10282:
.L10337:
	vldr.32	s13, .L10584+4
	vldr.32	s14, .L10584+8
	vmla.f32	s14, s15, s13
.LBE21799:
.LBE21798:
.LBE21797:
.LBE21796:
	vcvt.u32.f32	s15, s14
.LVL10283:
	vmov	r3, s15	@ int
	lsl	r3, r3, #24
.LVL10284:
.L10366:
.LBB21800:
.LBI21800:
.LBB21801:
.LBE21801:
.LBE21800:
	ldr	r8, [sp, #68]
	add	r6, sp, #292
.LBB21803:
.LBB21802:
	str	r3, [sp, #284]
.LVL10285:
.LBE21802:
.LBE21803:
	ldmia	r8!, {r0, r1, r2, r3}
	stmia	r6!, {r0, r1, r2, r3}
	ldr	r3, [r8]
	add	r4, sp, #312
	str	r3, [r6]
.LVL10286:
.LBB21804:
.LBI21804:
.LBB21805:
	ldr	r3, .L10584+120
.LBE21805:
.LBE21804:
	add	r5, sp, #172
.LBB21807:
.LBB21806:
	str	r3, [sp, #292]
.LVL10287:
.LBE21806:
.LBE21807:
	ldmia	r5!, {r0, r1, r2, r3}
	stmia	r4!, {r0, r1, r2, r3}
	ldr	r3, [r5]
	add	ip, sp, #332
	add	lr, sp, #192
	str	r3, [r4]
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	ldr	r3, [lr]
.LBB21808:
.LBB21809:
.LBB21810:
.LBB21811:
	mov	r4, #1
.LBE21811:
.LBE21810:
.LBE21809:
.LBE21808:
	str	r3, [ip]
	ldr	r5, [sp, #100]
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL10288:
	mov	r3, r5
	ldr	lr, [r3, #580]	@ float
.LVL10289:
	add	r3, r3, #540
	ldrsb	r3, [r3]
.LVL10290:
.LBB21819:
.LBB21816:
	ldr	r2, .L10584+140
.LBB21814:
.LBB21812:
	ldr	ip, .L10584+136
.LBE21812:
.LBE21814:
.LBE21816:
.LBE21819:
	mov	r1, r7
	ldr	r6, [r5, #572]	@ float
	ldr	r7, [r5, #568]	@ float
.LVL10291:
	ldr	r5, [r5, #576]	@ float
.LVL10292:
.LBB21820:
.LBI21808:
.LBB21817:
.LBB21815:
.LBI21810:
.LBB21813:
	strb	r4, [ip, r3]
.LVL10293:
.LBE21813:
.LBE21815:
.LBE21817:
.LBE21820:
	mov	r0, #0
.LBB21821:
.LBB21818:
	add	r3, r2, r3, lsl #4
.LVL10294:
	str	r5, [r3, #4]	@ float
	str	r7, [r3, #12]	@ float
	str	r6, [r3, #8]	@ float
	str	lr, [r3]	@ float
.LVL10295:
.LBE21818:
.LBE21821:
	bl	C3D_TexBind
.LVL10296:
	mov	r0, r4
	ldr	r1, [sp, #72]
	bl	C3D_TexBind
.LVL10297:
.LBB21822:
	mov	r4, #0
	add	r5, sp, #272
.LVL10298:
.L10343:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10299:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10300:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL10301:
	bne	.L10343
.LBE21822:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10344
.LVL10302:
.LBB21823:
.LBI21823:
.LBB21824:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10344
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10562
.LVL10303:
.L10344:
.LBE21824:
.LBE21823:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10304:
.L10345:
.LBB21825:
	mov	r4, #0
.LVL10305:
	ldr	r5, [sp, #76]
.LVL10306:
.L10346:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10307:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10308:
	ldr	r3, [lr]
	cmp	r4, #4
	add	r5, r5, #20
	str	r3, [ip]
.LVL10309:
	bne	.L10346
.LVL10310:
.L10547:
.LBE21825:
	mov	r4, #0
	ldr	r3, .L10584+72
	ldr	r0, [fp, #3768]
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
	bl	C3D_BindProgram
.LVL10311:
	strb	r4, [r9, #3209]
.L10267:
.LBE21729:
.LBE21728:
	mov	r2, #1
	ldr	r3, [r9, #3512]
	strb	r2, [r9, #3540]
	cmp	r3, #0
	ldrge	r1, [r9, #3420]
	addge	r3, r3, r3, lsl #5
	addge	r3, r1, r3, lsl #3
	strb	r2, [r9, #3552]
	strbge	r2, [r3, #41]
.LBB21828:
.LBB21829:
	mov	r2, #1
	mov	r1, #0
.LBE21829:
.LBE21828:
	ldr	r3, [fp, #3604]
	ldr	r0, [sp, #100]
	str	r3, [fp, #3608]
	ldr	r3, [r0, #784]
	add	r3, r3, r2
	str	r3, [r0, #784]
.LVL10312:
.LBB21831:
.LBI21828:
.LBB21830:
	ldrb	r0, [fp, #3630]	@ zero_extendqisi2
	ldr	r3, [fp, #3644]
	cmp	r0, r1
	str	r3, [fp, #3648]
	str	r2, [fp, #3660]
	strb	r2, [fp, #3664]
	strb	r1, [fp, #3772]
.LBE21830:
.LBE21831:
.LBB21832:
.LBB21257:
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L10186
.LVL10313:
.L10217:
.LBE21257:
.LBE21832:
.LBB21833:
.LBB21258:
	mov	r2, #0
	mov	r3, #1
.LVL10314:
	ldrb	r1, [fp, #3630]	@ zero_extendqisi2
.LBE21258:
.LBE21833:
	str	r5, [fp, #3608]
.LVL10315:
.LBB21834:
.LBI21255:
.LBB21259:
	cmp	r1, r2
	str	r7, [fp, #3648]
	str	r3, [fp, #3660]
	strb	r3, [fp, #3664]
	strb	r2, [fp, #3772]
	movne	r2, #0	@ movhi
	addne	r3, fp, #3616
	strhne	r2, [r3, #13]	@ unaligned
	b	.L10186
.LVL10316:
.L10549:
.LBE21259:
.LBE21834:
.LBB21835:
.LBI21835:
.LBB21836:
	mov	ip, #0
	add	r2, fp, #3616
	strb	ip, [fp, #3832]
.LVL10317:
	ldrh	r2, [r2, #13]	@ unaligned
	add	r1, r0, #15936
	str	r2, [sp, #128]
	mov	r2, r1
	add	lr, r0, #28672
	ldr	r0, [fp, #3660]
.LVL10318:
	ldr	r2, [r2, #8]	@ unaligned
	str	r0, [sp, #108]
.LVL10319:
	ldrb	r0, [fp, #3664]	@ zero_extendqisi2
	str	r1, [sp, #116]
	str	r0, [sp, #120]
	ldrb	r0, [fp, #3772]	@ zero_extendqisi2
	add	r3, sp, #272
	str	r0, [sp, #124]
	ldr	r0, [r1]	@ unaligned
	ldr	r1, [r1, #4]	@ unaligned
	ldr	r4, [fp, #3836]
	ldr	r6, [fp, #3840]
	str	r3, [sp, #132]
	stmia	r3!, {r0, r1, r2}
.LVL10320:
	ldr	r3, [lr, #564]
	cmp	r4, #1
	str	lr, [sp, #100]
	str	r6, [sp, #96]
	str	r3, [sp, #112]
.LVL10321:
	bls	.L10188
.LBB21837:
.LVL10322:
	cmp	r6, ip
	beq	.L10190
	add	r8, r10, #16192
	add	r8, r8, #8
.LVL10323:
	str	r7, [sp, #80]
.LBB21838:
.LBB21839:
	mov	r6, ip
	mov	r7, r8
	mov	r9, r5
	add	r3, r10, #19200
.LVL10324:
	str	r3, [sp, #88]
	ldrb	r2, [r8, #16]	@ zero_extendqisi2
.LBB21840:
.LBB21841:
	add	r3, r10, #16384
.LBE21841:
.LBE21840:
.LBE21839:
.LBE21838:
	str	ip, [sp, #84]
.LBB21864:
.LBB21861:
.LBB21856:
.LBB21851:
	str	r3, [sp, #92]
	str	r4, [sp, #76]
.LVL10325:
.L10191:
.LBE21851:
.LBE21856:
	cmp	r2, r6
	bls	.L10563
.L10208:
	ldr	r0, [r8, #4]!
.LVL10326:
.LBB21857:
.LBI21840:
.LBB21852:
	ldrb	r1, [r0, #4]	@ zero_extendqisi2
	and	r1, r1, #15
.LVL10327:
	add	r3, r1, #15
	and	r3, r3, #15
	cmp	r3, #2
	bls	.L10545
	cmp	r1, #12
	beq	.L10545
	ands	r3, r1, #11
	bne	.L10541
	ldr	r5, [r0]
	cmp	r5, #0
	beq	.L10541
.LBE21852:
.LBE21857:
	ldr	ip, [fp, #3852]
.LBB21858:
.LBB21853:
	ldr	lr, [ip, #20]
	ldr	r2, [ip, #24]
	mul	lr, r2, lr
.LVL10328:
.LBB21842:
	cmp	lr, #0
	ble	.L10541
	ldr	r2, [ip, #28]
	b	.L10197
.L10585:
	.align	2
.L10584:
	.word	1065353216
	.word	1132396544
	.word	1056964608
	.word	gpuCmdBuf
	.word	gpuCmdBufOffset
	.word	gpuCmdBufSize
	.word	logged_.4
	.word	logged_.8
	.word	3651
	.word	-1030792151
	.word	logged_.7
	.word	.LC272
	.word	.LC280
	.word	.LC276
	.word	logged_.6
	.word	.LC271
	.word	921140
	.word	3892
	.word	__C3D_Context
	.word	921155
	.word	983295
	.word	-8355712
	.word	.LC267
	.word	.LC274
	.word	.LC279
	.word	.LC265
	.word	.LC266
	.word	.LC273
	.word	.LC278
	.word	.LC281
	.word	983055
	.word	196611
	.word	6227188
	.word	65540
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	-831624408
	.word	1315859240
	.word	.LC81
	.word	.LC268
	.word	.LC269
	.word	.LC270
	.word	.LC275
	.word	65537
	.word	5505108
	.word	15663343
.LVL10329:
.L10564:
	add	r3, r3, #1
.LVL10330:
	cmp	lr, r3
	add	r2, r2, #60
	beq	.L10541
.LVL10331:
.L10197:
	cmp	r0, r2
	bne	.L10564
.LBE21842:
.LVL10332:
	ldr	r2, [r10, #736]
.LBB21843:
	mov	r4, #0
.LBE21843:
	sub	r2, ip, r2
	ldr	ip, .L10584+36
	asr	r2, r2, #2
	mul	r2, ip, r2
.LVL10333:
.LBB21846:
	ldrh	ip, [r0, #8]
	ldrh	lr, [r0, #10]
.LVL10334:
	str	ip, [sp, #64]
	ldr	ip, [sp, #88]
	str	r0, [sp, #68]
	add	ip, ip, #68
	str	r5, [sp, #72]
	b	.L10200
.LVL10335:
.L10198:
	add	r4, r4, #1
.LVL10336:
	cmp	r4, #16
	add	ip, ip, #20
	beq	.L10565
.LVL10337:
.L10200:
.LBB21844:
.LBE21844:
.LBB21845:
	ldr	r0, [ip]
	cmp	r2, r0
	bne	.L10198
	ldr	r0, [ip, #4]
	cmp	r0, r3
	bne	.L10198
	ldr	r0, [ip, #8]
	cmp	r0, r1
	bne	.L10198
	ldrh	r0, [ip, #12]
	cmp	r0, lr
	bne	.L10198
	ldrh	r0, [ip, #14]
	ldr	r5, [sp, #64]
	cmp	r0, r5
	bne	.L10198
.LVL10338:
	add	r3, r4, r4, lsl #2
.LVL10339:
	add	r3, r10, r3, lsl #2
	add	r3, r3, #19200
	ldrb	ip, [r3, #84]	@ zero_extendqisi2
	b	.L10199
.LVL10340:
.L10541:
.LBE21845:
.LBE21846:
.LBE21853:
.LBE21858:
.LBE21861:
.LBE21864:
.LBE21837:
.LBB21867:
	ldr	r3, .L10584+40
	mov	r5, r9
	ldrb	r2, [r3]	@ zero_extendqisi2
	ldr	r4, [sp, #76]
	cmp	r2, #0
	ldr	r7, [sp, #80]
.LBE21867:
.LBB21868:
	bne	.L10190
	mov	r2, #1
	mov	r1, r4
	ldr	r0, .L10584+44
	strb	r2, [r3]
	bl	logWarn
.LVL10341:
.LBE21868:
	ldr	r3, [fp, #3840]
.LBB21869:
	ldr	r4, [fp, #3836]
.LBE21869:
	str	r3, [sp, #96]
.L10188:
.LBB21870:
.LVL10342:
	cmp	r4, #0
	beq	.L10215
.LVL10343:
.L10190:
	mov	r4, #0
	ldr	r2, [sp, #96]
.L10216:
.LVL10344:
	mov	r1, #0
	mov	r0, r10
	bl	addHoldDraw
.LVL10345:
	ldr	r3, [fp, #3836]
	add	r4, r4, #1
.LVL10346:
	cmp	r4, r3
.LBE21870:
	ldr	r2, [fp, #3840]
.LBB21871:
	bcc	.L10216
	str	r2, [sp, #96]
.LVL10347:
.L10215:
.LBE21871:
	mov	r0, r10
	ldr	r1, [sp, #96]
	ldr	r2, [fp, #3844]
	bl	addHoldDraw
.LVL10348:
	mov	r2, #0
	str	r2, [fp, #3836]
	str	r2, [fp, #3840]
	str	r2, [fp, #3844]
	ldr	r2, [sp, #104]
	ldr	r1, [sp, #112]
	str	r2, [fp, #3608]
	ldr	r2, [sp, #100]
	ldr	r3, [sp, #132]
	str	r5, [fp, #3604]
	str	r7, [fp, #3644]
	str	r1, [r2, #564]
	ldmia	r3!, {r0, r1, r2}
	ldr	r3, [sp, #116]
	add	ip, fp, #3616
	str	r0, [r3]	@ unaligned
	str	r1, [r3, #4]	@ unaligned
	str	r2, [r3, #8]	@ unaligned
	ldr	r3, [sp, #108]
	str	r3, [fp, #3660]
	ldr	r3, [sp, #120]
	strb	r3, [fp, #3664]
	ldr	r3, [sp, #124]
	strb	r3, [fp, #3772]
	ldr	r3, [sp, #128]
	strh	r3, [ip, #13]	@ unaligned
.LVL10349:
	b	.L10187
.LVL10350:
.L10551:
.LBE21836:
.LBE21835:
.LBB21890:
	mov	r2, #1
	ldr	r0, .L10584+48
	strb	r2, [r3]
	bl	logWarn
.LVL10351:
	b	.L10259
.L10550:
.LBE21890:
.LBB21891:
.LBB21892:
	vldr.32	s13, .L10584+144
	vldr.32	s12, .L10584+148
	vmov.f32	s11, s13
	vmov.f32	s10, s12
	ldr	r3, [sp, #104]
	ldr	r2, [fp, #3600]
	add	r3, r3, r3, lsl #1
	add	r1, r5, r5, lsl #1
	add	r3, r2, r3, lsl #3
	add	r2, r2, r1, lsl #3
.L10221:
.LVL10352:
.LBB21893:
.LBB21894:
	vldr.32	s14, [r3]
.LVL10353:
	vcmpe.f32	s14, s10
	vldr.32	s15, [r3, #4]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s14
	vmovle.f32	s10, s14
.LVL10354:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s12
	vmovle.f32	s11, s14
.LVL10355:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s15
	vmovle.f32	s12, s15
.LVL10356:
	vmrs	APSR_nzcv, FPSCR
.LBE21894:
	add	r3, r3, #24
.LVL10357:
	vmovle.f32	s13, s15
.LVL10358:
	cmp	r2, r3
	bne	.L10221
.LVL10359:
.LBE21893:
.LBB21895:
	ldr	r3, [fp, #3660]
.LVL10360:
	cmp	r3, #0
	beq	.L10222
.LVL10361:
	ldr	r2, [fp, #3648]
	cmp	r3, #1
	str	r2, [sp, #136]
.LVL10362:
	beq	.L10371
.LVL10363:
	ldr	r2, [fp, #3652]
	cmp	r3, #2
	str	r2, [sp, #140]
.LVL10364:
	beq	.L10372
.LVL10365:
	ldr	r3, [fp, #3656]
	mov	r1, #2
	str	r3, [sp, #144]
.LVL10366:
	mov	r3, #3
.LVL10367:
.L10223:
.LBE21895:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	streq	r3, [sp, #76]
	beq	.L10226
	add	r1, r1, #2
	str	r1, [sp, #76]
.L10224:
.LVL10368:
	add	r3, sp, r3, lsl #2
.LVL10369:
	str	r2, [r3, #136]
.LBB21896:
.LVL10370:
.L10226:
.LBB21897:
	vcvt.f64.f32	d7, s10
	vmov.f64	d10, d7
	vcvt.f64.f32	d7, s11
	vmov.f64	d9, d7
	vcvt.f64.f32	d7, s12
	vmov.f64	d11, d7
	vcvt.f64.f32	d7, s13
.LBE21897:
	mov	r7, #0
.LBB21943:
	vmov.f64	d8, d7
.LBB21898:
.LBB21899:
	add	r3, r10, #15808
	add	r3, r3, #56
	str	r3, [sp, #80]
	add	r3, sp, #136
	str	r3, [sp, #72]
	add	r3, sp, #152
	add	r6, sp, #272
	add	r9, r10, #16384
	str	r3, [sp, #68]
	str	fp, [sp, #88]
.LVL10371:
.L10255:
.LBE21899:
.LBE21898:
	ldr	r3, [sp, #72]
	ldr	r4, [r3], #4
	str	r3, [sp, #72]
.LVL10372:
.LBB21936:
.LBI21898:
.LBB21929:
	ldr	r3, [sp, #80]
	cmp	r4, r3
	beq	.L10227
.LVL10373:
.LBB21900:
	ldr	ip, [r10, #740]
	cmp	ip, #0
	movne	r2, #0
	ldrne	r3, [r10, #736]
	beq	.L10229
.LVL10374:
.L10239:
.LBB21901:
	ldrb	r1, [r3]	@ zero_extendqisi2
	cmp	r1, #0
	beq	.L10231
	ldr	r5, [r3, #28]
	cmp	r5, #0
	beq	.L10231
.LVL10375:
.LBB21902:
	ldr	lr, [r3, #20]
	ldr	r1, [r3, #24]
	mul	lr, r1, lr
	cmp	lr, #0
	movgt	r0, #0
	ble	.L10231
.LVL10376:
.L10235:
.LBB21903:
.LBE21903:
.LBB21904:
	cmp	r4, r5
	ldr	r1, [r5, #52]
	beq	.L10233
	cmp	r4, r1
	beq	.L10375
.LBE21904:
	add	r0, r0, #1
.LVL10377:
	cmp	r0, lr
	add	r5, r5, #60
.LVL10378:
	bne	.L10235
.LVL10379:
.L10231:
.LBE21902:
.LBE21901:
	add	r2, r2, #1
.LVL10380:
	cmp	r2, ip
	add	r3, r3, #100
.LVL10381:
	bne	.L10239
.LVL10382:
.L10229:
.LBE21900:
.LBB21911:
	ldr	r3, [sp, #100]
	ldr	r3, [r3, #464]
	cmp	r3, #0
	beq	.L10240
	mov	r2, #0
	ldr	r1, [r3, #-16]
	sub	r3, r3, #4
.LBB21912:
.LBB21913:
.LVL10383:
.LBE21913:
.LBE21912:
	cmp	r1, r2
	ble	.L10240
.L10247:
.LBB21919:
	ldr	r5, [r3, #4]!
.LVL10384:
.LBB21914:
	add	ip, r5, #28
	cmp	r4, ip
	add	r0, r5, #52
	beq	.L10378
.LVL10385:
.LBE21914:
.LBE21919:
.LBB21920:
.LBB21915:
	cmp	r4, r0
	beq	.L10566
.LBE21915:
.LBE21920:
	add	r2, r2, #1
.LVL10386:
.LBB21921:
.LBB21916:
.LBE21916:
.LBE21921:
	cmp	r1, r2
	bgt	.L10247
.LVL10387:
.L10240:
.LBE21911:
.LBB21924:
	ldr	r1, [r9, #3424]
	cmp	r1, #0
	beq	.L10251
	ldr	r2, [r9, #3420]
	mov	r3, #0
	add	r2, r2, #12
	b	.L10250
.LVL10388:
.L10248:
	add	r3, r3, #1
.LVL10389:
	cmp	r3, r1
	add	r2, r2, #264
	beq	.L10251
.LVL10390:
.L10250:
	cmp	r4, r2
	bne	.L10248
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L10584+52
	bl	snprintf
.LVL10391:
.L10249:
.LBE21924:
.LBE21929:
.LBE21936:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10392:
	mov	r2, #40
	mov	r5, r0
.LVL10393:
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10394:
	bl	memset
.LVL10395:
	b	.L10230
.LVL10396:
.L10545:
.LBE21943:
.LBE21896:
.LBE21892:
.LBE21891:
.LBB21959:
.LBB21889:
.LBB21872:
.LBB21865:
.LBB21862:
	add	r6, r6, #1
.LVL10397:
	cmp	r2, r6
	bhi	.L10208
.L10563:
.LBE21862:
.LBE21865:
	ldr	r3, [sp, #84]
	ldr	r2, [sp, #96]
	add	r3, r3, #1
	cmp	r3, r2
	str	r3, [sp, #84]
.LVL10398:
	beq	.L10209
	add	r7, r7, #24
	mov	r8, r7
.LBB21866:
.LBB21863:
	mov	r6, #0
.LVL10399:
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	b	.L10191
.LVL10400:
.L10565:
.LBB21859:
.LBB21854:
	ldr	ip, [sp, #64]
	cmp	r1, #0
	mul	lr, ip, lr
	ldr	r0, [sp, #68]
	ldr	r5, [sp, #72]
.LVL10401:
	beq	.L10201
.LVL10402:
.LBB21847:
.LBB21848:
	cmp	lr, #0
	movne	r4, #0
.LVL10403:
	subne	r5, r5, #2
	strne	r8, [sp, #64]
	beq	.L10203
.LVL10404:
.L10207:
	ldrh	ip, [r5, #2]!
	add	r4, r4, #1
.LVL10405:
	add	ip, ip, #1
	tst	ip, #14
	moveq	ip, #1
	movne	ip, #0
.LVL10406:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L10207
.LVL10407:
.L10544:
	ldr	r8, [sp, #64]
.LVL10408:
.L10205:
.LBE21848:
.LBE21847:
	ldr	r5, [sp, #92]
	ldr	lr, [r5, #3204]
.LVL10409:
	add	r4, lr, #1
	and	lr, lr, #15
.LVL10410:
	add	lr, lr, lr, lsl #2
.LVL10411:
	add	lr, r10, lr, lsl #2
	str	r4, [r5, #3204]
.LVL10412:
	add	lr, lr, #19200
	ldrh	r4, [r0, #10]
.LVL10413:
	ldrh	r0, [r0, #8]
	strd	r2, [lr, #68]
.LVL10414:
	str	r1, [lr, #76]
	strh	r4, [lr, #80]	@ movhi
	strh	r0, [lr, #82]	@ movhi
	strb	ip, [lr, #84]
.LVL10415:
.L10199:
.LBE21854:
.LBE21859:
	cmp	ip, #0
	beq	.L10541
	ldrb	r2, [r7, #16]	@ zero_extendqisi2
	add	r6, r6, #1
.LVL10416:
	b	.L10191
.LVL10417:
.L10201:
.LBB21860:
.LBB21855:
.LBB21849:
.LBB21850:
	cmp	lr, #0
	movne	r4, r1
.LVL10418:
	subne	r5, r5, #4
	strne	r8, [sp, #64]
	beq	.L10203
.LVL10419:
.L10206:
	ldr	ip, [r5, #4]!
	add	r4, r4, #1
.LVL10420:
	add	ip, ip, #1
	tst	ip, #254
	moveq	ip, #1
	movne	ip, #0
.LVL10421:
	cmp	lr, r4
	movls	r8, #0
	andhi	r8, ip, #1
	cmp	r8, #0
	bne	.L10206
	b	.L10544
.LVL10422:
.L10203:
.LBE21850:
.LBE21849:
	mov	ip, #1
	b	.L10205
.LVL10423:
.L10209:
.LBE21855:
.LBE21860:
.LBE21863:
.LBE21866:
.LBE21872:
.LBB21873:
	ldr	r2, .L10584+56
	mov	r5, r9
	ldrb	r3, [r2]	@ zero_extendqisi2
.LVL10424:
	ldr	r4, [sp, #76]
	cmp	r3, #0
	ldr	r7, [sp, #80]
.LBE21873:
.LVL10425:
.LBB21874:
	bne	.L10214
	b	.L10567
.LVL10426:
.L10568:
.LBE21874:
.LBB21875:
.LBB21876:
	bl	C3D_GetTexEnv
.LVL10427:
	mov	r3, #4
	mov	r2, #2
	mov	r6, r3
.LVL10428:
.L10212:
.LBB21877:
.LBI21877:
.LBB21878:
	strh	r2, [r0, #16]	@ movhi
.LVL10429:
.LBE21878:
.LBE21877:
	mov	r1, #0
	mov	r0, r10
	ldr	r2, [fp, #3840]
	strb	r3, [fp, #3833]
	bl	addHoldDraw
.LVL10430:
.LBE21876:
	subs	r4, r4, r6
.LVL10431:
	beq	.L10210
.LVL10432:
.L10214:
.LBB21883:
	cmp	r4, #3
	mov	r0, #0
	bhi	.L10568
.LVL10433:
	cmp	r4, #1
	beq	.L10569
	bl	C3D_GetTexEnv
.LVL10434:
	mov	r3, #2
	mov	r2, #1
	mov	r6, r3
	b	.L10212
.L10569:
.LVL10435:
	bl	C3D_GetTexEnv
.LVL10436:
.LBB21881:
.LBB21879:
	mov	r1, #0
.LBE21879:
.LBE21881:
	ldr	r2, [fp, #3840]
.LBB21882:
.LBB21880:
	strh	r1, [r0, #16]	@ movhi
.LVL10437:
.LBE21880:
.LBE21882:
	mov	r0, r10
	strb	r4, [fp, #3833]
	bl	addHoldDraw
.LVL10438:
.LBE21883:
.L10210:
.LBE21875:
	mov	r0, #0
	bl	C3D_GetTexEnv
.LVL10439:
.LBB21884:
.LBI21884:
.LBB21885:
	mov	r3, #0
	strh	r3, [r0, #16]	@ movhi
.LVL10440:
.LBE21885:
.LBE21884:
	mov	r3, #1
	strb	r3, [fp, #3833]
	ldr	r3, [fp, #3840]
	str	r3, [sp, #96]
	b	.L10215
.LVL10441:
.L10567:
.LBB21886:
	mov	r3, #1
	mov	r1, r4
	ldr	r0, .L10584+60
	strb	r3, [r2]
	bl	logWarn
.LVL10442:
.LBE21886:
.LBB21887:
	ldr	r4, [fp, #3836]
.LBE21887:
.LBB21888:
.LVL10443:
	cmp	r4, #0
	bne	.L10214
	b	.L10210
.LVL10444:
.L10554:
.LBE21888:
.LBE21889:
.LBE21959:
.LBB21960:
.LBI21276:
.LBB21548:
	add	r8, sp, #272
.LBB21278:
	mov	r4, r0
.LBE21278:
	mov	r5, r8
.LBB21291:
.LBB21279:
.LBB21280:
	mov	r6, r0
.LBE21280:
.LBE21279:
.LBE21291:
	ldr	r2, [fp, #3644]
	add	r7, sp, #152
.LBB21292:
.LBB21293:
	ldr	r3, [r2, #12]
.LBE21293:
.LBE21292:
	str	r2, [sp, #72]
.LVL10445:
.LBB21295:
.LBI21292:
.LBB21294:
	bic	r3, r3, #6
	str	r3, [r2, #12]
.LVL10446:
.LBE21294:
.LBE21295:
	ldr	r3, [sp, #100]
.LBB21296:
.LBB21286:
.LBB21281:
	str	r7, [sp, #76]
.LBE21281:
.LBE21286:
.LBE21296:
	ldrb	r3, [r3, #628]	@ zero_extendqisi2
	str	r3, [sp, #68]
.LVL10447:
.LBB21297:
.L10269:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10448:
	mov	lr, r7
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r5, r5, #20
	str	r3, [lr]
.LBB21287:
.LBI21279:
.LBB21282:
	ldr	r3, .L10584+120
.LBE21282:
.LBE21287:
	add	r4, r4, #1
.LVL10449:
.LBB21288:
.LBB21283:
	str	r3, [r5, #-20]
	mvn	r3, #0
.LBE21283:
.LBE21288:
	cmp	r4, #6
.LBB21289:
.LBB21284:
	stmdb	r5, {r3, r6}
.LBE21284:
.LBE21289:
	add	r7, r7, #20
.LBB21290:
.LBB21285:
	str	r6, [r5, #-16]
	str	r6, [r5, #-12]
.LBE21285:
.LBE21290:
.LVL10450:
	bne	.L10269
.LBE21297:
	ldr	r3, [sp, #68]
	ldr	r7, [sp, #76]
	cmp	r3, #2
	beq	.L10570
.LVL10451:
.LBB21298:
.LBI21298:
.LBB21299:
.LBI21299:
.LBB21300:
.LBE21300:
.LBE21299:
.LBB21304:
.LBI21304:
.LBB21305:
.LBE21305:
.LBE21304:
.LBB21307:
.LBI21307:
.LBB21308:
.LBE21308:
.LBE21307:
.LBB21311:
.LBI21311:
.LBB21312:
.LBE21312:
.LBE21311:
.LBE21298:
.LBB21323:
.LBI21323:
.LBB21324:
.LBI21324:
.LBB21325:
.LBE21325:
.LBE21324:
.LBB21329:
.LBI21329:
.LBB21330:
.LBE21330:
.LBE21329:
.LBB21332:
.LBI21332:
.LBB21333:
.LBE21333:
.LBE21332:
.LBB21335:
.LBI21335:
.LBB21336:
.LBE21336:
.LBE21335:
.LBE21323:
.LBB21346:
.LBI21346:
.LBB21347:
.LBI21347:
.LBB21348:
.LBE21348:
.LBE21347:
.LBB21351:
.LBI21351:
.LBB21352:
.LBE21352:
.LBE21351:
.LBB21354:
.LBI21354:
.LBB21355:
.LBE21355:
.LBE21354:
.LBB21357:
.LBI21357:
.LBB21358:
.LBE21358:
.LBE21357:
.LBE21346:
.LBB21365:
.LBI21365:
.LBB21366:
.LBI21366:
.LBB21367:
.LBE21367:
.LBE21366:
.LBB21370:
.LBI21370:
.LBB21371:
.LBE21371:
.LBE21370:
.LBB21373:
.LBI21373:
.LBB21374:
.LBE21374:
.LBE21373:
.LBB21376:
.LBI21376:
.LBB21377:
.LBE21377:
.LBE21376:
.LBE21365:
.LBB21384:
.LBI21384:
.LBB21385:
.LBE21385:
.LBE21384:
.LBB21389:
.LBB21339:
.LBB21326:
	mvn	r3, #0
.LBE21326:
.LBE21339:
.LBE21389:
.LBB21390:
.LBB21315:
.LBB21301:
	mov	r1, #16
.LBE21301:
.LBE21315:
.LBE21390:
.LBB21391:
.LBB21386:
	mov	r0, #223
.LBE21386:
.LBE21391:
.LBB21392:
.LBB21340:
.LBB21327:
	str	r3, [sp, #304]
.LBE21327:
.LBE21340:
.LBE21392:
.LBB21393:
.LBB21379:
.LBB21368:
	str	r3, [sp, #344]
.LBE21368:
.LBE21379:
.LBE21393:
.LBB21394:
.LBB21316:
.LBB21309:
	mov	r2, #4
.LBE21309:
.LBE21316:
.LBE21394:
.LBB21395:
.LBB21341:
.LBB21337:
	mov	r3, #2
.LBE21337:
.LBE21341:
.LBE21395:
.LBB21396:
.LBB21387:
	add	ip, sp, #352
.LVL10452:
.LBE21387:
.LBE21396:
.LBB21397:
.LBB21317:
.LBB21302:
	str	r6, [sp, #288]
.LBE21302:
.LBE21317:
.LBE21397:
.LBB21398:
.LBB21342:
.LBB21328:
	str	r6, [sp, #296]
.LBE21328:
.LBE21342:
.LBB21343:
.LBB21334:
	str	r4, [sp, #300]
.LBE21334:
.LBE21343:
.LBE21398:
.LBB21399:
.LBB21380:
.LBB21375:
	str	r4, [sp, #340]
.LBE21375:
.LBE21380:
.LBE21399:
.LBB21400:
.LBB21360:
.LBB21349:
	str	r6, [sp, #328]
.LBE21349:
.LBE21360:
.LBE21400:
.LBB21401:
.LBB21381:
.LBB21369:
	str	r6, [sp, #336]
.LBE21369:
.LBE21381:
.LBE21401:
.LBB21402:
.LBB21388:
	strh	r0, [ip]	@ movhi
.LVL10453:
.LBE21388:
.LBE21402:
.LBB21403:
.LBI21403:
.LBB21404:
.LBE21404:
.LBE21403:
.LBB21406:
.LBB21318:
.LBB21303:
	str	r1, [sp, #276]
.LBE21303:
.LBE21318:
.LBE21406:
.LBB21407:
.LBB21361:
.LBB21350:
	str	r1, [sp, #316]
.LBE21350:
.LBE21361:
.LBE21407:
.LBB21408:
.LBB21409:
	add	r1, sp, #380
.LBE21409:
.LBE21408:
.LBB21412:
.LBB21319:
.LBB21310:
	str	r2, [sp, #280]
.LBE21310:
.LBE21319:
.LBE21412:
.LBB21413:
.LBB21344:
.LBB21338:
	str	r3, [sp, #308]
.LBE21338:
.LBE21344:
.LBE21413:
.LBB21414:
.LBB21362:
.LBB21356:
	str	r2, [sp, #320]
.LBE21356:
.LBE21362:
.LBE21414:
.LBB21415:
.LBB21410:
	strh	r2, [r1]	@ movhi
.LBE21410:
.LBE21415:
.LBB21416:
.LBB21417:
	add	r2, sp, #368
.LBE21417:
.LBE21416:
.LBB21420:
.LBB21382:
.LBB21378:
	str	r3, [sp, #348]
.LBE21378:
.LBE21382:
.LBE21420:
.LBB21421:
.LBB21418:
	strh	r3, [r2]	@ movhi
.LBE21418:
.LBE21421:
.LBB21422:
.LBB21405:
	mov	r3, #1
	add	r2, sp, #360
	strh	r3, [r2]	@ movhi
.LVL10454:
.LBE21405:
.LBE21422:
.LBB21423:
.LBI21416:
.LBB21419:
.LBE21419:
.LBE21423:
.LBB21424:
.LBI21424:
.LBB21425:
.LBE21425:
.LBE21424:
.LBB21428:
.LBB21320:
.LBB21313:
	ldr	r3, .L10584+84
.LBE21313:
.LBE21320:
.LBE21428:
.LBB21429:
.LBB21426:
	add	r2, sp, #372
.LVL10455:
.LBE21426:
.LBE21429:
.LBB21430:
.LBB21321:
.LBB21314:
	str	r3, [sp, #284]
.LBE21314:
.LBE21321:
.LBE21430:
.LBB21431:
.LBB21363:
.LBB21359:
	str	r3, [sp, #324]
.LBE21359:
.LBE21363:
.LBE21431:
.LBB21432:
.LBB21345:
.LBB21331:
	ldr	r3, .L10584+80
	str	r3, [sp, #292]
.LBE21331:
.LBE21345:
.LBE21432:
.LBB21433:
.LBB21383:
.LBB21372:
	str	r3, [sp, #332]
.LBE21372:
.LBE21383:
.LBE21433:
.LBB21434:
.LBB21322:
.LBB21306:
	ldr	r3, .L10584+64
	str	r3, [sp, #272]
.LBE21306:
.LBE21322:
.LBE21434:
.LBB21435:
.LBB21364:
.LBB21353:
	add	r3, r3, #32
	str	r3, [sp, #312]
.LBE21353:
.LBE21364:
.LBE21435:
.LBB21436:
.LBB21427:
	ldr	r3, .L10584+68
	strh	r3, [r2]	@ movhi
.LVL10456:
.LBE21427:
.LBE21436:
.LBB21437:
.LBI21408:
.LBB21411:
.L10271:
.LBE21411:
.LBE21437:
	ldr	r5, [sp, #100]
.LBB21438:
.LBB21439:
.LBB21440:
.LBB21441:
	mov	r4, #1
.LBE21441:
.LBE21440:
.LBE21439:
.LBE21438:
	ldr	r0, [r5, #536]
	bl	C3D_BindProgram
.LVL10457:
	mov	r3, r5
	vldr.32	s13, [r5, #656]
	vldr.32	s14, [r5, #660]
	vldr.32	s15, [r5, #664]
	vldr.32	s11, [r5, #668]
.LVL10458:
	vldr.32	s12, [r5, #672]
	ldr	lr, [r3, #684]	@ float
	add	r3, r3, #540
	ldrsb	r2, [r3]
.LVL10459:
.LBB21453:
.LBI21438:
.LBB21448:
.LBB21445:
.LBI21440:
.LBB21442:
.LBE21442:
.LBE21445:
	ldr	r1, .L10584+140
.LBE21448:
.LBE21453:
	ldrsb	r3, [r3, #1]
.LBB21454:
.LBB21449:
.LBB21446:
.LBB21443:
	ldr	ip, .L10584+136
.LBE21443:
.LBE21446:
.LBE21449:
.LBE21454:
	ldr	r6, [r5, #676]	@ float
	ldr	r5, [r5, #680]	@ float
.LBB21455:
.LBB21450:
.LBB21447:
.LBB21444:
	strb	r4, [ip, r2]
.LVL10460:
.LBE21444:
.LBE21447:
.LBE21450:
.LBE21455:
	mov	r0, #0
.LBB21456:
.LBB21451:
	add	r2, r1, r2, lsl #4
.LVL10461:
.LBE21451:
.LBE21456:
.LBB21457:
.LBB21458:
.LBB21459:
.LBB21460:
	strb	r4, [ip, r3]
.LBE21460:
.LBE21459:
	add	r3, r1, r3, lsl #4
.LBE21458:
.LBE21457:
	ldr	r1, [sp, #72]
.LBB21464:
.LBB21452:
	vstr.32	s13, [r2, #12]
	vstr.32	s14, [r2, #8]
	vstr.32	s15, [r2, #4]
	vstr.32	s11, [r2]
.LVL10462:
.LBE21452:
.LBE21464:
.LBB21465:
.LBI21457:
.LBB21463:
.LBB21462:
.LBI21459:
.LBB21461:
.LBE21461:
.LBE21462:
	vstr.32	s12, [r3, #12]
	str	r6, [r3, #8]	@ float
	str	r5, [r3, #4]	@ float
	str	lr, [r3]	@ float
.LVL10463:
.LBE21463:
.LBE21465:
	bl	C3D_TexBind
.LVL10464:
	ldr	r3, [sp, #68]
	mov	r0, r4
	cmp	r3, #2
	beq	.L10571
	ldr	r4, [sp, #72]
	mov	r1, r4
	bl	C3D_TexBind
.LVL10465:
	mov	r1, r4
	mov	r0, #2
	bl	C3D_TexBind
.LVL10466:
.L10273:
.LBB21466:
	mov	r4, #0
.LVL10467:
.L10274:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10468:
	mov	lr, r8
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10469:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r8, r8, #20
	str	r3, [ip]
.LVL10470:
	bne	.L10274
.LBE21466:
	ldr	r3, [sp, #68]
	cmp	r3, #2
	beq	.L10275
	mov	r1, #2
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10471:
	mov	r0, r10
	ldr	r1, [fp, #3608]
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10472:
	add	r3, r10, #20480
	mov	r0, #3
	ldrb	r1, [r3, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10473:
.L10276:
.LBB21467:
	mov	r4, #0
.LVL10474:
.L10277:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10475:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10476:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10477:
	bne	.L10277
.LVL10478:
.L10546:
.LBE21467:
.LBE21548:
.LBE21960:
.LBB21961:
.LBB21723:
.LBB21553:
	mov	r4, #0
	ldr	r3, .L10584+72
.LBE21553:
	ldr	r0, [fp, #3768]
.LBB21554:
	str	r4, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10479:
	str	r4, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10480:
.LBE21554:
	bl	C3D_BindProgram
.LVL10481:
	strb	r4, [r9, #3209]
.LVL10482:
	b	.L10267
.L10556:
.LBE21723:
.LBE21961:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	mov	r0, r10
	cmp	r3, #26
	ldr	r1, [sp, #64]
	beq	.L10572
.LVL10483:
	cmp	r3, #27
	beq	.L10573
	bl	drawProphecyBatch
.LVL10484:
	b	.L10267
.LVL10485:
.L10570:
.LBB21962:
.LBB21549:
.LBB21468:
.LBI21468:
.LBB21469:
.LBI21469:
.LBB21470:
.LBE21470:
.LBE21469:
.LBB21473:
.LBI21473:
.LBB21474:
.LBE21474:
.LBE21473:
.LBB21477:
.LBI21477:
.LBB21478:
.LBE21478:
.LBE21477:
.LBB21480:
.LBI21480:
.LBB21481:
.LBE21481:
.LBE21480:
.LBE21468:
.LBB21491:
.LBI21491:
.LBB21492:
.LBI21492:
.LBB21493:
.LBE21493:
.LBE21492:
.LBB21496:
.LBI21496:
.LBB21497:
.LBE21497:
.LBE21496:
.LBB21500:
.LBI21500:
.LBB21501:
.LBE21501:
.LBE21500:
.LBB21503:
.LBI21503:
.LBB21504:
.LBE21504:
.LBE21503:
.LBB21507:
.LBB21494:
	mvn	r3, #0
	str	r3, [sp, #304]
.LBE21494:
.LBE21507:
.LBB21508:
.LBB21505:
	ldr	r3, [sp, #68]
.LBE21505:
.LBE21508:
.LBE21491:
.LBB21514:
.LBB21515:
	add	r2, sp, #328
.LBE21515:
.LBE21514:
.LBB21518:
.LBB21509:
.LBB21502:
	str	r4, [sp, #300]
.LBE21502:
.LBE21509:
.LBB21510:
.LBB21506:
	str	r3, [sp, #308]
.LVL10486:
.LBE21506:
.LBE21510:
.LBE21518:
.LBB21519:
.LBI21514:
.LBB21516:
.LBE21516:
.LBE21519:
.LBB21520:
.LBB21484:
.LBB21471:
	str	r6, [sp, #288]
.LBE21471:
.LBE21484:
.LBE21520:
.LBB21521:
.LBB21511:
.LBB21495:
	str	r6, [sp, #296]
.LBE21495:
.LBE21511:
.LBE21521:
.LBB21522:
.LBB21517:
	strh	r3, [r2]	@ movhi
.LVL10487:
.LBE21517:
.LBE21522:
.LBB21523:
.LBI21523:
.LBB21524:
.LBE21524:
.LBE21523:
.LBB21526:
.LBB21485:
.LBB21479:
	mov	r3, #4
	str	r3, [sp, #280]
.LBE21479:
.LBE21485:
.LBB21486:
.LBB21472:
	mov	r3, #16
	str	r3, [sp, #276]
.LBE21472:
.LBE21486:
.LBE21526:
.LBB21527:
.LBB21525:
	mov	r3, #3
	add	r2, sp, #332
.LVL10488:
	strh	r3, [r2]	@ movhi
.LVL10489:
.LBE21525:
.LBE21527:
.LBB21528:
.LBI21528:
.LBB21529:
.LBE21529:
.LBE21528:
.LBB21532:
.LBB21533:
	mov	r3, #1
	add	r2, sp, #348
.LVL10490:
	strh	r3, [r2, #2]	@ movhi
.LBE21533:
.LBE21532:
.LBB21536:
.LBB21530:
	ldr	r3, [sp, #336]
.LBE21530:
.LBE21536:
	ldr	r4, [sp, #100]
.LVL10491:
.LBB21537:
.LBB21531:
	bic	r3, r3, #16711680
	bic	r3, r3, #53248
	orr	r3, r3, #8192
	str	r3, [sp, #336]
.LVL10492:
.LBE21531:
.LBE21537:
.LBB21538:
.LBI21532:
.LBB21534:
.LBE21534:
.LBE21538:
.LBB21539:
.LBB21487:
.LBB21475:
	ldr	r3, .L10584+76
.LBE21475:
.LBE21487:
.LBE21539:
	ldr	ip, [sp, #72]
.LBB21540:
.LBB21488:
.LBB21476:
	str	r3, [sp, #272]
.LBE21476:
.LBE21488:
.LBE21540:
.LBB21541:
.LBB21512:
.LBB21498:
	ldr	r3, .L10584+80
.LBE21498:
.LBE21512:
.LBE21541:
	add	lr, r4, #632
.LBB21542:
.LBB21513:
.LBB21499:
	str	r3, [sp, #292]
.LBE21499:
.LBE21513:
.LBE21542:
.LBB21543:
.LBB21489:
.LBB21482:
	ldr	r3, .L10584+84
.LBE21482:
.LBE21489:
.LBE21543:
.LBB21544:
.LBB21535:
	add	r2, r2, #2
.LBE21535:
.LBE21544:
.LBB21545:
.LBB21490:
.LBB21483:
	str	r3, [sp, #284]
.LBE21483:
.LBE21490:
.LBE21545:
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
.LVL10493:
	ldm	ip, {r0, r1}
	stm	lr, {r0, r1}
.LVL10494:
.LBB21546:
.LBI21546:
.LBB21547:
	ldr	r3, [r4, #644]
	orr	r3, r3, #6
	str	r3, [r4, #644]
.LVL10495:
	b	.L10271
.LVL10496:
.L10375:
.LBE21547:
.LBE21546:
.LBE21549:
.LBE21962:
.LBB21963:
.LBB21954:
.LBB21949:
.LBB21944:
.LBB21937:
.LBB21930:
.LBB21925:
.LBB21909:
.LBB21907:
.LBB21905:
	ldr	r3, .L10584+100
.LVL10497:
.L10234:
	ldrb	ip, [r5, #41]	@ zero_extendqisi2
	ldr	lr, .L10584+152
	cmp	ip, #0
	ldr	r1, .L10584+88
	movne	r1, lr
	ldr	ip, [r5, #24]
	str	r0, [sp, #4]
	str	r2, [sp]
	str	r1, [sp, #8]
	mov	r0, r6
.LVL10498:
	mov	r1, #160
	ldr	r2, .L10584+92
.LVL10499:
	str	ip, [sp, #12]
	bl	snprintf
.LVL10500:
	ldr	fp, [r5, #56]
.LVL10501:
.L10237:
.LBE21905:
.LBE21907:
.LBE21909:
.LBE21925:
.LBE21930:
.LBE21937:
	mov	r0, r4
	bl	CtrTextures_hashTexels
.LVL10502:
	mov	r5, r0
.LVL10503:
	mov	r2, #40
	mov	r1, #0
	ldr	r0, [sp, #68]
.LVL10504:
	bl	memset
.LVL10505:
	cmp	fp, #0
	cmpne	r5, fp
	bne	.L10574
.LVL10506:
.L10230:
	ldr	r3, [sp, #68]
	str	r5, [sp, #56]
	str	r3, [sp, #60]
	ldrh	r3, [r4, #8]
	ldr	r0, .L10584+96
	str	r3, [sp, #52]
	ldrh	r3, [r4, #10]
	str	r3, [sp, #48]
	ldrb	r3, [r4, #4]	@ zero_extendqisi2
	and	r3, r3, #15
	str	r3, [sp, #44]
	ldr	r3, [r4]
	vstr.64	d8, [sp, #24]
	vstr.64	d11, [sp, #16]
	vstr.64	d9, [sp, #8]
	vstr.64	d10, [sp]
	str	r3, [sp, #40]
	str	r7, [sp, #32]
	str	r6, [sp, #36]
	ldr	r3, [sp, #64]
	ldr	r2, [r9, #3512]
	ldr	r1, [r8, #348]
	bl	logInfo
.LVL10507:
.LBE21944:
	ldr	r3, [sp, #76]
	add	r7, r7, #1
.LVL10508:
	cmp	r7, r3
	bne	.L10255
	ldr	fp, [sp, #88]
	b	.L10220
.LVL10509:
.L10233:
.LBB21945:
.LBB21938:
.LBB21931:
.LBB21926:
.LBB21910:
.LBB21908:
.LBB21906:
	ldr	ip, .L10584+100
	cmp	r4, r1
	ldr	r3, .L10584+104
.LVL10510:
	moveq	r3, ip
	b	.L10234
.LVL10511:
.L10227:
.LBE21906:
.LBE21908:
.LBE21910:
.LBE21926:
	ldr	r3, .L10584+108
.LBE21931:
.LBE21938:
	mov	r2, #40
.LBB21939:
.LBB21932:
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
.LVL10512:
.LBE21932:
.LBE21939:
	ldr	r0, [sp, #68]
	mov	r1, #0
	bl	memset
.LVL10513:
	mov	r5, #0
	b	.L10230
.LVL10514:
.L10574:
	mov	r3, fp
	mov	r1, #40
	ldr	r2, .L10584+112
	ldr	r0, [sp, #68]
	bl	snprintf
.LVL10515:
	b	.L10230
.LVL10516:
.L10553:
.LBE21945:
.LBE21949:
.LBE21954:
.LBE21963:
.LBB21964:
.LBB21275:
.LBB21267:
	mov	r0, #1
	ldr	r2, [r5]
	strb	r0, [r3]
	ldr	r1, [r4]
	ldr	r0, .L10584+116
	bl	logWarn
.LVL10517:
	b	.L10266
.L10552:
.LBE21267:
	mov	r0, #16384
	bl	CtrGpu_canWrapCommandBuffer
.LVL10518:
	cmp	r0, #0
	beq	.L10262
	mov	r0, r10
	bl	flushVertexCache
.LVL10519:
.LBB21268:
.LBI21268:
.LBB21269:
	mov	r3, #0
	str	r3, [r9, #3544]
	ldrb	r3, [r9, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10263
	mov	r1, #1
	mov	r0, r10
	bl	reserveGxCommands.part.0.constprop.0
.LVL10520:
.L10263:
.LBE21269:
.LBE21268:
	ldr	r3, [r4]
	ldr	r2, [r5]
	add	r3, r3, #8192
	cmp	r3, r2
	bls	.L10257
	mov	r0, #0
	bl	C3D_FrameSplit
.LVL10521:
	bl	CtrGpu_wrapCommandBuffer
.LVL10522:
	mov	r1, #0
	ldr	r2, [sp, #100]
	ldr	r3, [r2, #792]
	add	r3, r3, #1
	str	r3, [r2, #792]
.LBB21270:
	ldr	r3, [r9, #3424]
.LBE21270:
	strb	r1, [r9, #3540]
.LBB21271:
	cmp	r3, r1
.LBE21271:
	strb	r1, [r9, #3552]
.LBB21272:
.LVL10523:
	beq	.L10264
	ldr	r2, [r9, #3420]
	add	r3, r3, r3, lsl #5
	add	r3, r2, r3, lsl #3
.LVL10524:
.L10265:
	strb	r1, [r2, #41]
	add	r2, r2, #264
	cmp	r3, r2
	bne	.L10265
.L10264:
.LBE21272:
.LVL10525:
.LBB21273:
.LBI21273:
.LBB21274:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10257
	mov	r0, r10
	bl	applyAllState
.LVL10526:
	b	.L10257
.LVL10527:
.L10555:
.LBE21274:
.LBE21273:
.LBE21275:
.LBE21964:
.LBB21965:
.LBI21551:
.LBB21724:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10528:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
	add	r0, r10, #15808
	lsrne	r3, r3, #5
.LVL10529:
.LBB21555:
.LBI21555:
.LBB21556:
.LBE21556:
.LBE21555:
	add	r0, r0, #56
.LBB21561:
.LBB21557:
	cmp	r1, r0
	moveq	r2, #0
	andne	r2, r3, #1
	add	r7, sp, #272
.LBE21557:
.LBE21561:
.LBB21562:
	mov	r5, #0
.LBE21562:
.LBB21575:
.LBB21576:
	mov	r4, r7
.LBE21576:
.LBE21575:
.LBB21578:
.LBB21558:
	ldr	lr, [r1, #12]
	rsb	r2, r2, #0
	bic	lr, lr, #6
	and	r2, r2, #6
.LBE21558:
.LBE21578:
	ldr	ip, [r8, #2324]
.LBB21579:
.LBB21559:
	orr	r2, r2, lr
.LBE21559:
.LBE21579:
	ldr	r0, [r8, #2328]
.LBB21580:
.LBB21560:
	str	r2, [r1, #12]
.LVL10530:
.LBE21560:
.LBE21580:
.LBB21581:
.LBI21581:
.LBB21582:
	ldr	r2, [ip, #12]
	rsb	r3, r3, #0
.LVL10531:
	and	r3, r3, #6
.LVL10532:
	bic	r2, r2, #6
	orr	r2, r2, r3
	str	r2, [ip, #12]
.LVL10533:
.LBE21582:
.LBE21581:
.LBB21583:
.LBI21575:
.LBB21577:
	ldr	r2, [r0, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r0, #12]
.LVL10534:
.LBE21577:
.LBE21583:
.LBB21584:
.LBB21563:
.LBB21564:
	str	r1, [sp, #72]
	str	r6, [sp, #76]
.LVL10535:
.L10281:
.LBE21564:
.LBE21563:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10536:
	mov	lr, r6
	mov	ip, r0
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21570:
.LBB21565:
	ldr	r2, .L10584+120
.LBE21565:
.LBE21570:
	str	r3, [lr]
.LBB21571:
.LBI21563:
.LBB21566:
	mov	r3, #0
.LBE21566:
.LBE21571:
	add	r4, r4, #20
.LBB21572:
.LBB21567:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21567:
.LBE21572:
	add	r5, r5, #1
.LVL10537:
	cmp	r5, #6
.LBB21573:
.LBB21568:
	strd	r2, [r4, #-8]
.LBE21568:
.LBE21573:
	add	r6, r6, #20
.LBB21574:
.LBB21569:
	str	r3, [r4, #-12]
.LBE21569:
.LBE21574:
.LVL10538:
	bne	.L10281
.LBE21584:
	ldrb	r2, [r8, #2320]	@ zero_extendqisi2
	ldrb	r3, [r8, #2396]	@ zero_extendqisi2
	cmp	r2, #1
	ldr	r1, [sp, #72]
	ldr	r6, [sp, #76]
	lsl	r3, r3, #24
.LVL10539:
	beq	.L10575
	cmp	r2, #4
	beq	.L10576
.LVL10540:
.LBB21585:
.LBI21585:
.LBB21586:
.LBE21586:
.LBE21585:
.LBB21588:
.LBB21589:
	mov	r2, #95
.LBE21589:
.LBE21588:
.LBB21592:
.LBB21593:
	str	r3, [sp, #344]
.LBE21593:
.LBE21592:
.LBB21595:
.LBB21596:
	mov	r3, #1
.LVL10541:
.LBE21596:
.LBE21595:
.LBB21599:
.LBB21590:
	add	r0, sp, #312
	strh	r2, [r0]	@ movhi
.LBE21590:
.LBE21599:
.LBB21600:
.LBB21597:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE21597:
.LBE21600:
.LBB21601:
.LBB21602:
	add	r2, sp, #340
	strh	r3, [r2]	@ movhi
.LBE21602:
.LBE21601:
.LBB21604:
.LBB21605:
	mov	r3, #239
	add	r2, sp, #332
	strh	r3, [r2]	@ movhi
.LBE21605:
.LBE21604:
.LBB21607:
.LBB21608:
	ldr	r3, [sp, #296]
.LBE21608:
.LBE21607:
.LBB21611:
.LBB21612:
	add	r0, sp, #316
.LBE21612:
.LBE21611:
.LBB21618:
.LBB21609:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #512
	str	r3, [sp, #296]
.LBE21609:
.LBE21618:
.LBB21619:
.LBB21613:
	add	r3, sp, #316
	ldrh	r2, [r3]
.LBE21613:
.LBE21619:
.LBB21620:
.LBB21621:
	add	r3, sp, #336
	ldrh	r3, [r3]
.LBE21621:
.LBE21620:
.LBB21626:
.LBB21614:
	bic	r2, r2, #4032
	bic	r2, r2, #15
.LBE21614:
.LBE21626:
.LBB21627:
.LBB21622:
	bic	r3, r3, #4048
.LBE21622:
.LBE21627:
.LBB21628:
.LBB21615:
	orr	r2, r2, #48
.LBE21615:
.LBE21628:
.LBB21629:
.LBB21623:
	bic	r3, r3, #15
.LBE21623:
.LBE21629:
.LBB21630:
.LBB21616:
	strh	r2, [r0]	@ movhi
.LBE21616:
.LBE21630:
.LBB21631:
.LBB21624:
	orr	r3, r3, #32
	add	r2, sp, #336
	strh	r3, [r2]	@ movhi
.LBE21624:
.LBE21631:
.LBB21632:
.LBB21587:
	ldr	r3, .L10584+124
	str	r3, [sp, #272]
.LVL10542:
.LBE21587:
.LBE21632:
.LBB21633:
.LBI21633:
.LBB21634:
	ldr	r3, .L10584+172
	str	r3, [sp, #280]
.LVL10543:
.LBE21634:
.LBE21633:
.LBB21635:
.LBI21635:
.LBB21636:
.LBE21636:
.LBE21635:
.LBB21638:
.LBI21607:
.LBB21610:
.LBE21610:
.LBE21638:
.LBB21639:
.LBI21639:
.LBB21640:
.LBE21640:
.LBE21639:
.LBB21642:
.LBB21637:
	ldr	r3, .L10584+128
	str	r3, [sp, #292]
.LBE21637:
.LBE21642:
.LBB21643:
.LBB21641:
	ldr	r3, .L10584+132
	str	r3, [sp, #300]
.LVL10544:
.LBE21641:
.LBE21643:
.LBB21644:
.LBI21588:
.LBB21591:
.LBE21591:
.LBE21644:
.LBB21645:
.LBI21611:
.LBB21617:
.LBE21617:
.LBE21645:
.LBB21646:
.LBI21595:
.LBB21598:
.LBE21598:
.LBE21646:
.LBB21647:
.LBI21604:
.LBB21606:
.LBE21606:
.LBE21647:
.LBB21648:
.LBI21620:
.LBB21625:
.LBE21625:
.LBE21648:
.LBB21649:
.LBI21601:
.LBB21603:
.LBE21603:
.LBE21649:
.LBB21650:
.LBI21592:
.LBB21594:
.L10283:
.LBE21594:
.LBE21650:
	ldr	r0, [r8, #2312]
	str	r1, [sp, #68]
	bl	C3D_BindProgram
.LVL10545:
.LBB21651:
.LBB21652:
.LBB21653:
.LBB21654:
.LBB21655:
.LBB21656:
	mov	lr, #1
.LBE21656:
.LBE21655:
.LBE21654:
.LBE21653:
	add	r0, r10, #22784
	ldrsb	r3, [r0, #12]
	ldr	ip, .L10584+136
	ldr	r2, .L10584+140
	ldr	r1, [sp, #68]
	add	ip, r3, ip
	add	r2, r2, r3, lsl #4
	add	r3, r0, #28
	add	r0, r0, #92
.LVL10546:
.L10285:
	vldr.32	s14, [r3]
	vldr.32	s15, [r3, #4]
	ldr	r5, [r3, #8]	@ float
	ldr	r4, [r3, #12]	@ float
.LVL10547:
.LBB21663:
.LBI21653:
.LBB21661:
.LBB21659:
.LBI21655:
.LBB21657:
.LBE21657:
.LBE21659:
.LBE21661:
.LBE21663:
.LBE21652:
	add	r3, r3, #16
.LVL10548:
	cmp	r3, r0
.LBB21665:
.LBB21664:
.LBB21662:
	vstr.32	s14, [r2, #12]
	vstr.32	s15, [r2, #8]
	str	r5, [r2, #4]	@ float
.LBB21660:
.LBB21658:
	strb	lr, [ip], #1
.LVL10549:
.LBE21658:
.LBE21660:
	str	r4, [r2], #16	@ float
.LVL10550:
.LBE21662:
.LBE21664:
.LBE21665:
	bne	.L10285
.LBE21651:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10551:
	mov	r0, #1
	ldr	r1, [r8, #2324]
	bl	C3D_TexBind
.LVL10552:
	mov	r0, #2
	ldr	r1, [r8, #2328]
	bl	C3D_TexBind
.LVL10553:
.LBB21666:
	mov	r4, #0
.LVL10554:
.L10286:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10555:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10556:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10557:
	bne	.L10286
.LBE21666:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10287
.LVL10558:
.LBB21667:
.LBI21667:
.LBB21668:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10287
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10577
.LVL10559:
.L10287:
.LBE21668:
.LBE21667:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10560:
.L10288:
.LBB21669:
	mov	r4, #0
.LVL10561:
.L10289:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10562:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10563:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10564:
	bne	.L10289
	b	.L10546
.LVL10565:
.L10275:
.LBE21669:
.LBE21724:
.LBE21965:
.LBB21966:
.LBB21550:
	mov	r5, #1
	mov	r2, r4
	mov	r4, #0
.LVL10566:
	mov	r3, #7
	mov	r1, r4
	mov	r0, r4
	strd	r4, [sp]
	bl	C3D_AlphaBlend
.LVL10567:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10568:
	mov	r2, r5
	mov	r3, r4
	mov	r1, r4
	mov	r0, r4
	str	r4, [sp, #4]
	str	r5, [sp]
	bl	C3D_AlphaBlend
.LVL10569:
	b	.L10276
.LVL10570:
.L10571:
	add	r1, r10, #29184
	add	r1, r1, #120
	bl	C3D_TexBind
.LVL10571:
	b	.L10273
.LVL10572:
.L10378:
.LBE21550:
.LBE21966:
.LBB21967:
.LBB21955:
.LBB21950:
.LBB21946:
.LBB21940:
.LBB21933:
.LBB21927:
.LBB21922:
.LBB21917:
	mov	r0, #120
	mov	fp, #0
.LVL10573:
.L10242:
	ldrb	r2, [r5, #22]	@ zero_extendqisi2
.LVL10574:
	add	r3, r5, fp
	ldrb	ip, [r3, #76]	@ zero_extendqisi2
	ldrb	lr, [r5, #20]	@ zero_extendqisi2
	ldr	r3, .L10584+152
	cmp	r2, #0
	ldr	r1, .L10584+156
	moveq	r1, r3
	cmp	lr, #0
	ldr	r2, .L10584+160
	moveq	r2, r3
	cmp	ip, #0
	ldr	lr, .L10584+164
	movne	lr, r3
	ldmib	r5, {r3, ip}
	str	lr, [sp, #84]
	ldr	lr, [r5, #84]
	str	lr, [sp, #36]
	ldrsh	lr, [r5, #14]
	str	lr, [sp, #32]
	ldrsh	lr, [r5, #12]
	str	lr, [sp, #28]
	ldrsh	lr, [r5, #18]
	str	lr, [sp, #24]
	ldrsh	lr, [r5, #16]
	str	r0, [sp, #4]
	str	lr, [sp, #20]
	ldr	lr, [sp, #84]
	str	r1, [sp, #8]
	str	r2, [sp, #12]
	mov	r1, #160
	mov	r0, r6
	ldr	r2, .L10584+168
	str	ip, [sp]
	str	lr, [sp, #16]
	add	r5, r5, fp, lsl #2
.LVL10575:
	bl	snprintf
.LVL10576:
	ldr	fp, [r5, #92]
.LVL10577:
	b	.L10237
.LVL10578:
.L10575:
.LBE21917:
.LBE21922:
.LBE21927:
.LBE21933:
.LBE21940:
.LBE21946:
.LBE21950:
.LBE21955:
.LBE21967:
.LBB21968:
.LBB21725:
.LBB21670:
.LBI21670:
.LBB21671:
.LBE21671:
.LBE21670:
.LBB21673:
.LBI21673:
.LBB21674:
.LBE21674:
.LBE21673:
.LBB21677:
.LBI21677:
.LBB21678:
.LBE21678:
.LBE21677:
.LBB21680:
.LBB21681:
	str	r3, [sp, #304]
.LBE21681:
.LBE21680:
.LBB21683:
.LBB21675:
	ldr	r3, [sp, #276]
.LVL10579:
.LBE21675:
.LBE21683:
.LBB21684:
.LBB21685:
	add	r2, sp, #296
.LBE21685:
.LBE21684:
.LBB21688:
.LBB21676:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #276]
.LBE21676:
.LBE21688:
.LBB21689:
.LBB21686:
	add	r3, sp, #296
	ldrh	r3, [r3]
	bic	r3, r3, #4048
	bic	r3, r3, #15
	orr	r3, r3, #32
	strh	r3, [r2]	@ movhi
.LBE21686:
.LBE21689:
.LBB21690:
.LBB21679:
	ldr	r3, .L10584+172
	str	r3, [sp, #280]
.LVL10580:
.LBE21679:
.LBE21690:
.LBB21691:
.LBI21691:
.LBB21692:
.LBE21692:
.LBE21691:
.LBB21694:
.LBB21695:
	str	r3, [sp, #300]
.LBE21695:
.LBE21694:
.LBB21697:
.LBB21672:
	ldr	r3, .L10584+176
	str	r3, [sp, #272]
.LBE21672:
.LBE21697:
.LBB21698:
.LBB21693:
	ldr	r3, .L10584+180
	str	r3, [sp, #292]
.LVL10581:
.LBE21693:
.LBE21698:
.LBB21699:
.LBI21684:
.LBB21687:
.LBE21687:
.LBE21699:
.LBB21700:
.LBI21694:
.LBB21696:
.LBE21696:
.LBE21700:
.LBB21701:
.LBI21680:
.LBB21682:
	b	.L10283
.LVL10582:
.L10557:
.LBE21682:
.LBE21701:
.LBE21725:
.LBE21968:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawShoujoBatch
.LVL10583:
	b	.L10267
.L10558:
.LVL10584:
.LBB21969:
.LBI21969:
.LBB21970:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r6, [fp, #3644]
.LVL10585:
	cmp	r3, #0
	beq	.L10295
.LVL10586:
	cmp	r3, #2
	bne	.L10297
.LVL10587:
.L10296:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r6, r3
	movne	r3, #6
	moveq	r3, #0
.L10298:
.LVL10588:
.LBB21971:
.LBI21971:
.LBB21972:
.LBE21972:
.LBE21971:
.LBB21974:
	mov	r5, #0
	add	r2, sp, #272
.LBE21974:
.LBB21983:
.LBB21973:
	mov	r4, r2
	str	r2, [sp, #72]
	ldr	r2, [r6, #12]
	add	r7, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r7, [sp, #68]
	str	r3, [r6, #12]
.LVL10589:
.LBE21973:
.LBE21983:
.LBB21984:
.L10299:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10590:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB21975:
.LBB21976:
	ldr	r2, .L10586+4
.LBE21976:
.LBE21975:
	str	r3, [lr]
.LBB21980:
.LBI21975:
.LBB21977:
	mov	r3, #0
.LBE21977:
.LBE21980:
	add	r4, r4, #20
.LBB21981:
.LBB21978:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE21978:
.LBE21981:
	add	r5, r5, #1
.LVL10591:
	cmp	r5, #6
.LBB21982:
.LBB21979:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE21979:
.LBE21982:
.LVL10592:
	bne	.L10299
.LBE21984:
.LVL10593:
.LBB21985:
.LBI21985:
.LBB21986:
.LBE21986:
.LBE21985:
.LBB21989:
.LBB21987:
	ldr	r3, .L10586+8
.LBE21987:
.LBE21989:
	ldr	r0, [r8, #2312]
.LBB21990:
.LBB21988:
	str	r3, [sp, #272]
.LVL10594:
.LBE21988:
.LBE21990:
.LBB21991:
.LBI21991:
.LBB21992:
	ldr	r3, .L10586+12
	str	r3, [sp, #280]
.LVL10595:
.LBE21992:
.LBE21991:
	bl	C3D_BindProgram
.LVL10596:
.LBB21993:
	mov	ip, #0
.LBB21994:
.LBB21995:
.LBB21996:
.LBB21997:
.LBB21998:
	mov	lr, #1
.LBE21998:
.LBE21997:
.LBE21996:
.LBE21995:
	add	r3, r10, #22784
	ldrsb	r3, [r3, #12]
	ldr	r0, .L10586+16
	ldr	r2, .L10586+20
	add	r0, r3, r0
	add	r2, r2, r3, lsl #4
.LVL10597:
.L10300:
	and	r3, ip, #1
	add	r3, r10, r3, lsl #4
	add	r3, r3, #22528
	ldr	r5, [r3, #116]	@ float
	ldr	r4, [r3, #120]	@ float
	ldr	r1, [r3, #124]	@ float
.LBE21994:
	add	ip, ip, #1
.LVL10598:
.LBB22005:
	ldr	r3, [r3, #128]	@ float
.LBE22005:
	cmp	ip, #4
.LBB22006:
.LVL10599:
.LBB22004:
.LBI21995:
.LBB22003:
.LBB22001:
.LBI21997:
.LBB21999:
.LBE21999:
.LBE22001:
	str	r5, [r2, #12]	@ float
	str	r4, [r2, #8]	@ float
	str	r1, [r2, #4]	@ float
.LBB22002:
.LBB22000:
	strb	lr, [r0], #1
.LVL10600:
.LBE22000:
.LBE22002:
	str	r3, [r2], #16	@ float
.LVL10601:
.LBE22003:
.LBE22004:
.LBE22006:
	bne	.L10300
.LBE21993:
.LBB22007:
	mov	r4, #0
.LBE22007:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10602:
	mov	r1, r6
	mov	r0, #1
	bl	C3D_TexBind
.LVL10603:
.LBB22008:
	ldr	r5, [sp, #72]
.LVL10604:
.L10301:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10605:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10606:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10607:
	bne	.L10301
.LBE22008:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10302
.LVL10608:
.LBB22009:
.LBI22009:
.LBB22010:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10302
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10578
.LVL10609:
.L10302:
.LBE22010:
.LBE22009:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10610:
.L10303:
.LBB22011:
	mov	r4, #0
.LVL10611:
.L10304:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10612:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10613:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10614:
	bne	.L10304
	b	.L10547
.LVL10615:
.L10295:
.LBE22011:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10296
.LVL10616:
.L10297:
.LBE21970:
.LBE21969:
.LBB22015:
.LBB21726:
.LBB21702:
	mov	r3, #0
	b	.L10298
.LVL10617:
.L10560:
.LBE21702:
.LBE21726:
.LBE22015:
.LBB22016:
.LBI22016:
.LBB22017:
.LBB22018:
	mov	r7, r4
	add	r2, sp, #272
.LBE22018:
	mov	r4, r2
.LBB22027:
.LBB22019:
.LBB22020:
	mov	r5, r7
	add	r3, sp, #152
.LBE22020:
.LBE22019:
.LBE22027:
	ldr	r6, [fp, #3644]
.LVL10618:
.LBB22028:
	str	r3, [sp, #76]
	str	r2, [sp, #72]
.LBE22028:
	str	r3, [sp, #68]
.LVL10619:
.L10316:
.LBB22029:
	mov	r0, r7
	bl	C3D_GetTexEnv
.LVL10620:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
	add	r4, r4, #20
	str	r3, [lr]
.LBB22024:
.LBI22019:
.LBB22021:
	ldr	r3, .L10586+4
.LBE22021:
.LBE22024:
	add	r7, r7, #1
.LVL10621:
.LBB22025:
.LBB22022:
	str	r3, [r4, #-20]
	mvn	r3, #0
.LBE22022:
.LBE22025:
	cmp	r7, #6
.LBB22026:
.LBB22023:
	stmdb	r4, {r3, r5}
	str	r5, [r4, #-16]
	str	r5, [r4, #-12]
.LBE22023:
.LBE22026:
.LVL10622:
	bne	.L10316
.LBE22029:
	ldrb	r7, [r8, #2401]	@ zero_extendqisi2
.LVL10623:
	cmp	r7, #1
	beq	.L10579
	cmp	r7, #2
	str	r5, [sp]
	beq	.L10580
.LVL10624:
.LBB22030:
.LBI22030:
.LBB22031:
.LBE22031:
.LBE22030:
.LBB22034:
.LBI22034:
.LBB22035:
	mov	r4, #1
.LBE22035:
.LBE22034:
	mov	r1, #0
.LBB22038:
.LBB22032:
	ldr	r3, .L10586+24
.LBE22032:
.LBE22038:
.LBB22039:
.LBB22036:
	add	r0, sp, #280
.LBE22036:
.LBE22039:
	mov	r2, #4
.LBB22040:
.LBB22033:
	str	r3, [sp, #272]
.LBE22033:
.LBE22040:
	str	r4, [sp, #4]
	mov	r3, #2
.LBB22041:
.LBB22037:
	strh	r4, [r0]	@ movhi
.LVL10625:
.LBE22037:
.LBE22041:
	mov	r0, r1
	bl	C3D_AlphaBlend
.LVL10626:
	ldr	r6, [sp, #100]
.LVL10627:
	add	r5, r10, #22784
	ldr	r0, [r6, #536]
	bl	C3D_BindProgram
.LVL10628:
.LBB22042:
.LBB22043:
	mov	r1, #1065353216
	mov	r2, #0
.LBE22043:
.LBE22042:
	add	ip, r6, #540
	ldrsb	ip, [ip]
.LVL10629:
.LBB22053:
.LBI22042:
.LBB22050:
.LBB22044:
.LBI22044:
.LBB22045:
.LBE22045:
.LBE22044:
	ldr	r3, .L10586+20
.LBB22048:
.LBB22046:
	ldr	lr, .L10586+16
.LBE22046:
.LBE22048:
	add	r3, r3, ip, lsl #4
.LBE22050:
.LBE22053:
	mov	r0, #0
.LBB22054:
.LBB22051:
	str	r1, [r3, #12]	@ float
	str	r1, [r3, #8]	@ float
.LBE22051:
.LBE22054:
	add	r1, r5, #112
.LBB22055:
.LBB22052:
.LBB22049:
.LBB22047:
	strb	r4, [lr, ip]
.LVL10630:
.LBE22047:
.LBE22049:
	str	r2, [r3, #4]	@ float
	str	r2, [r3]	@ float
.LVL10631:
.LBE22052:
.LBE22055:
	bl	C3D_TexBind
.LVL10632:
	mov	r0, r4
	add	r1, r5, #136
	bl	C3D_TexBind
.LVL10633:
.L10320:
.LBB22056:
	mov	r4, #0
	ldr	r5, [sp, #72]
.LVL10634:
.L10322:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10635:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10636:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10637:
	bne	.L10322
.LBE22056:
.LBB22057:
	mov	r4, #0
.LVL10638:
.LBE22057:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawRange
.LVL10639:
.LBB22058:
	ldr	r5, [sp, #76]
.LVL10640:
.L10323:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10641:
	mov	lr, r5
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10642:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r5, r5, #20
	str	r3, [ip]
.LVL10643:
	bne	.L10323
.LBE22058:
	cmp	r7, #2
	beq	.L10324
.LVL10644:
.LBB22059:
	mov	r1, #0
	ldr	r3, .L10586+28
.LBE22059:
	ldr	r0, [fp, #3768]
.LBB22060:
	str	r1, [r3, #284]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #16777216
	str	r2, [r3, #32]	@ unaligned
.LVL10645:
	str	r1, [r3, #288]	@ unaligned
	ldr	r2, [r3, #32]	@ unaligned
	orr	r2, r2, #33554432
	str	r2, [r3, #32]	@ unaligned
.LVL10646:
.LBE22060:
	bl	C3D_BindProgram
.LVL10647:
.L10324:
	ldrb	r3, [r8, #2401]	@ zero_extendqisi2
	cmp	r3, #1
	beq	.L10325
	mov	r0, r10
	bl	applyBlend
.LVL10648:
.L10325:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L10267
.L10559:
.LBE22017:
.LBE22016:
.LVL10649:
.LBB22143:
.LBI22143:
.LBB22144:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
	ldr	r1, [fp, #3644]
.LVL10650:
	cmp	r3, #0
	beq	.L10306
.LVL10651:
	cmp	r3, #2
	bne	.L10308
.LVL10652:
.L10307:
	add	r3, r10, #15808
	add	r3, r3, #56
	cmp	r1, r3
	movne	r3, #6
	moveq	r3, #0
.L10309:
.LVL10653:
.LBB22145:
.LBI22145:
.LBB22146:
	add	r7, sp, #272
.LBE22146:
.LBE22145:
.LBB22148:
	mov	r5, #0
.LBE22148:
.LBB22157:
.LBB22147:
	mov	r4, r7
	ldr	r2, [r1, #12]
	add	r6, sp, #152
	bic	r2, r2, #6
	orr	r3, r2, r3
	str	r6, [sp, #68]
	str	r3, [r1, #12]
.LVL10654:
.LBE22147:
.LBE22157:
.LBB22158:
.L10310:
	mov	r0, r5
	bl	C3D_GetTexEnv
.LVL10655:
	ldr	r3, [sp, #68]
	mov	ip, r0
	mov	lr, r3
	add	r3, r3, #20
	str	r3, [sp, #68]
	ldmia	ip!, {r0, r1, r2, r3}
	stmia	lr!, {r0, r1, r2, r3}
	ldr	r3, [ip]
.LBB22149:
.LBB22150:
	ldr	r2, .L10586+4
.LBE22150:
.LBE22149:
	str	r3, [lr]
.LBB22154:
.LBI22149:
.LBB22151:
	mov	r3, #0
.LBE22151:
.LBE22154:
	add	r4, r4, #20
.LBB22155:
.LBB22152:
	strd	r2, [r4, #-20]
	mvn	r2, #0
.LBE22152:
.LBE22155:
	add	r5, r5, #1
.LVL10656:
	cmp	r5, #6
.LBB22156:
.LBB22153:
	strd	r2, [r4, #-8]
	str	r3, [r4, #-12]
.LBE22153:
.LBE22156:
.LVL10657:
	bne	.L10310
.LBE22158:
.LVL10658:
.LBB22159:
.LBI22159:
.LBB22160:
.LBE22160:
.LBE22159:
.LBB22162:
.LBI22162:
.LBB22163:
.LBE22163:
.LBE22162:
.LBB22165:
.LBI22165:
.LBB22166:
.LBE22166:
.LBE22165:
.LBB22169:
.LBB22170:
	mov	r1, #62
.LBE22170:
.LBE22169:
.LBB22173:
.LBB22167:
	mov	r3, #2
.LBE22167:
.LBE22173:
.LBB22174:
.LBB22175:
	mov	r2, #253
.LBE22175:
.LBE22174:
.LBB22178:
.LBB22171:
	add	r0, sp, #292
	strh	r1, [r0]	@ movhi
.LBE22171:
.LBE22178:
.LBB22179:
.LBB22168:
	add	r1, sp, #288
	strh	r3, [r1]	@ movhi
.LVL10659:
.LBE22168:
.LBE22179:
.LBB22180:
.LBB22181:
	add	r1, sp, #308
	strh	r3, [r1]	@ movhi
.LBE22181:
.LBE22180:
.LBB22183:
.LBB22176:
	add	r1, sp, #312
	strh	r2, [r1]	@ movhi
.LBE22176:
.LBE22183:
.LBB22184:
.LBB22185:
	add	r1, sp, #372
	strh	r2, [r1, #2]	@ movhi
.LBE22185:
.LBE22184:
.LBB22188:
.LBB22189:
	add	r2, sp, #320
	strh	r3, [r2]	@ movhi
.LBE22189:
.LBE22188:
.LBB22191:
.LBB22192:
	add	r2, sp, #328
	strh	r3, [r2]	@ movhi
.LBE22192:
.LBE22191:
.LBB22194:
.LBB22195:
	mov	r3, #5
	add	r2, sp, #300
	strh	r3, [r2]	@ movhi
.LBE22195:
.LBE22194:
.LBB22197:
.LBB22198:
	ldr	r3, [sp, #336]
.LBE22198:
.LBE22197:
.LBB22201:
	mov	r4, #0
.LBE22201:
.LBB22202:
.LBB22199:
	bic	r3, r3, #16449536
	bic	r3, r3, #53248
	orr	r3, r3, #270336
	str	r3, [sp, #336]
.LBE22199:
.LBE22202:
.LBB22203:
.LBB22204:
	ldr	r3, [sp, #376]
.LBE22204:
.LBE22203:
.LBB22207:
.LBB22186:
	add	r1, r1, #2
.LBE22186:
.LBE22207:
.LBB22208:
.LBB22205:
	bic	r3, r3, #16646144
	bic	r3, r3, #61440
	orr	r3, r3, #65536
	str	r3, [sp, #376]
.LBE22205:
.LBE22208:
.LBB22209:
.LBB22210:
	ldr	r3, [sp, #356]
	and	r3, r3, #-16777216
	orr	r3, r3, #25088
	str	r3, [sp, #356]
.LBE22210:
.LBE22209:
.LBB22212:
.LBB22213:
	ldr	r3, .L10586+32
	str	r3, [sp, #340]
.LBE22213:
.LBE22212:
.LBB22215:
.LBB22216:
	str	r3, [sp, #348]
.LBE22216:
.LBE22215:
.LBB22218:
.LBB22161:
	ldr	r3, .L10586+36
	str	r3, [sp, #272]
.LVL10660:
.LBE22161:
.LBE22218:
.LBB22219:
.LBB22164:
	ldr	r3, .L10586+40
	str	r3, [sp, #280]
.LVL10661:
.LBE22164:
.LBE22219:
.LBB22220:
.LBI22220:
.LBB22221:
	ldr	r3, [r8, #2284]
	str	r3, [sp, #284]
.LVL10662:
.LBE22221:
.LBE22220:
.LBB22222:
.LBI22169:
.LBB22172:
.LBE22172:
.LBE22222:
.LBB22223:
.LBI22194:
.LBB22196:
.LBE22196:
.LBE22223:
.LBB22224:
.LBI22180:
.LBB22182:
.LBE22182:
.LBE22224:
.LBB22225:
.LBI22225:
.LBB22226:
	ldr	r3, [r8, #2288]
	str	r3, [sp, #304]
.LVL10663:
.LBE22226:
.LBE22225:
.LBB22227:
.LBI22174:
.LBB22177:
.LBE22177:
.LBE22227:
.LBB22228:
.LBI22188:
.LBB22190:
.LBE22190:
.LBE22228:
.LBB22229:
.LBI22191:
.LBB22193:
.LBE22193:
.LBE22229:
.LBB22230:
.LBI22230:
.LBB22231:
.LBE22231:
.LBE22230:
.LBB22233:
.LBI22212:
.LBB22214:
.LBE22214:
.LBE22233:
.LBB22234:
.LBI22215:
.LBB22217:
.LBE22217:
.LBE22234:
.LBB22235:
.LBI22197:
.LBB22200:
.LBE22200:
.LBE22235:
.LBB22236:
.LBI22236:
.LBB22237:
.LBE22237:
.LBE22236:
.LBB22239:
.LBI22209:
.LBB22211:
.LBE22211:
.LBE22239:
.LBB22240:
.LBI22240:
.LBB22241:
.LBE22241:
.LBE22240:
.LBB22243:
.LBB22232:
	ldr	r3, .L10586+44
	str	r3, [sp, #332]
.LBE22232:
.LBE22243:
.LBB22244:
.LBB22238:
	add	r3, r3, #3552
	add	r3, r3, #4
	str	r3, [sp, #352]
.LBE22238:
.LBE22244:
.LBB22245:
.LBB22242:
	ldr	r3, .L10586+48
	str	r3, [sp, #360]
.LVL10664:
.LBE22242:
.LBE22245:
.LBB22246:
.LBI22246:
.LBB22247:
.LBE22247:
.LBE22246:
.LBB22249:
.LBI22249:
.LBB22250:
	ldr	r3, [r8, #2292]
	str	r3, [sp, #364]
.LVL10665:
.LBE22250:
.LBE22249:
.LBB22251:
.LBI22251:
.LBB22252:
.LBE22252:
.LBE22251:
.LBB22254:
.LBI22184:
.LBB22187:
.LBE22187:
.LBE22254:
.LBB22255:
.LBI22203:
.LBB22206:
.LBE22206:
.LBE22255:
.LBB22256:
.LBB22248:
	ldr	r3, .L10586+52
	str	r3, [sp, #370]	@ unaligned
.LBE22248:
.LBE22256:
.LBB22257:
.LBB22253:
	ldr	r3, .L10586+12
	str	r3, [sp, #380]
.LVL10666:
.LBE22253:
.LBE22257:
.LBB22258:
.L10311:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10667:
	mov	lr, r7
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10668:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r7, r7, #20
	str	r3, [ip]
.LVL10669:
	bne	.L10311
.LBE22258:
	mov	r1, #1
	mov	r0, #3
	bl	C3D_TexEnvBufUpdate
.LVL10670:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3608]
	cmp	r3, #0
	beq	.L10312
.LVL10671:
.LBB22259:
.LBI22259:
.LBB22260:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10312
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10581
.LVL10672:
.L10312:
.LBE22260:
.LBE22259:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawRange
.LVL10673:
.L10313:
	mov	r0, #3
	ldrb	r1, [r8, #1627]	@ zero_extendqisi2
	bl	C3D_TexEnvBufUpdate
.LVL10674:
.LBB22261:
	mov	r4, #0
.LVL10675:
.L10314:
	mov	r0, r4
	bl	C3D_GetTexEnv
.LVL10676:
	mov	lr, r6
	mov	ip, r0
	ldmia	lr!, {r0, r1, r2, r3}
	stmia	ip!, {r0, r1, r2, r3}
	add	r4, r4, #1
.LVL10677:
	ldr	r3, [lr]
	cmp	r4, #6
	add	r6, r6, #20
	str	r3, [ip]
.LVL10678:
	bne	.L10314
	b	.L10325
.LVL10679:
.L10576:
.LBE22261:
.LBE22144:
.LBE22143:
.LBB22264:
.LBB21727:
.LBB21703:
.LBI21703:
.LBB21704:
.LBE21704:
.LBE21703:
.LBB21706:
.LBB21707:
	ldr	r3, [sp, #296]
.LVL10680:
	and	r3, r3, #-16777216
	orr	r3, r3, #65536
	orr	r3, r3, #48
	str	r3, [sp, #296]
.LVL10681:
.LBE21707:
.LBE21706:
.LBB21709:
.LBB21710:
	ldr	r3, .L10586+12
	str	r3, [sp, #280]
.LBE21710:
.LBE21709:
.LBB21712:
.LBB21713:
	str	r3, [sp, #300]
.LBE21713:
.LBE21712:
.LBB21715:
.LBB21705:
	ldr	r3, .L10586+56
	str	r3, [sp, #272]
.LVL10682:
.LBE21705:
.LBE21715:
.LBB21716:
.LBI21709:
.LBB21711:
.LBE21711:
.LBE21716:
.LBB21717:
.LBI21717:
.LBB21718:
.LBE21718:
.LBE21717:
.LBB21720:
.LBI21706:
.LBB21708:
.LBE21708:
.LBE21720:
.LBB21721:
.LBI21712:
.LBB21714:
.LBE21714:
.LBE21721:
.LBB21722:
.LBB21719:
	ldr	r3, .L10586+60
	str	r3, [sp, #292]
	b	.L10283
.LVL10683:
.L10577:
.LBE21719:
.LBE21722:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10684:
	b	.L10288
.LVL10685:
.L10573:
.LBE21727:
.LBE22264:
	bl	drawHologramBatch
.LVL10686:
	b	.L10267
.LVL10687:
.L10572:
	bl	drawTexScrollBatch
.LVL10688:
	b	.L10267
.LVL10689:
.L10566:
.LBB22265:
.LBB21956:
.LBB21951:
.LBB21947:
.LBB21941:
.LBB21934:
.LBB21928:
.LBB21923:
.LBB21918:
	mov	r0, #121
	mov	fp, #1
	b	.L10242
.LVL10690:
.L10535:
.LBE21918:
.LBE21923:
.LBE21928:
.LBE21934:
.LBE21941:
.LBE21947:
.LBE21951:
.LBE21956:
.LBE22265:
.LBB22266:
.LBB21827:
.LBB21826:
.LBB21787:
.LBB21785:
	cmp	r3, #255
.LBB21782:
.LBB21777:
.LBB21772:
.LBB21769:
	movne	r5, #255
.LBE21769:
.LBE21772:
.LBE21777:
.LBE21782:
	bne	.L10365
.LVL10691:
.L10341:
.LBB21783:
.LBB21778:
.LBB21773:
.LBB21770:
	mov	r3, #-16777216
	b	.L10366
.LVL10692:
.L10534:
.LBE21770:
.LBE21773:
.LBE21778:
.LBE21783:
	cmp	r3, #0
	bne	.L10365
.LVL10693:
.L10339:
.LBB21784:
.LBB21779:
.LBB21774:
.LBB21771:
	mov	r3, #0
	b	.L10366
.LVL10694:
.L10562:
.LBE21771:
.LBE21774:
.LBE21779:
.LBE21784:
.LBE21785:
.LBE21787:
.LBE21826:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10695:
	b	.L10345
.LVL10696:
.L10306:
.LBE21827:
.LBE22266:
.LBB22267:
.LBB22262:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10307
.LVL10697:
.L10308:
.LBE22262:
.LBE22267:
.LBB22268:
.LBB22013:
.LBB22012:
	mov	r3, #0
	b	.L10309
.LVL10698:
.L10222:
.LBE22012:
.LBE22013:
.LBE22268:
.LBB22269:
.LBB21957:
	ldr	r2, [sp, #100]
	ldr	r2, [r2, #564]
	cmp	r2, #0
	movne	r1, #1
	strne	r1, [sp, #76]
	bne	.L10224
	b	.L10220
.LVL10699:
.L10372:
.LBB21952:
	mov	r1, #1
	b	.L10223
.LVL10700:
.L10327:
.LBE21952:
.LBE21957:
.LBE22269:
.LBB22270:
	cmp	r3, #0
	beq	.L10347
.LVL10701:
	cmp	r3, #2
	bne	.L10349
.LVL10702:
.L10348:
	add	r3, r10, #15808
	add	r3, r3, #56
	subs	r3, r7, r3
	movne	r3, #1
.L10350:
.LVL10703:
.LBB22271:
.LBI22271:
.LBB22272:
	ldr	r2, [r7, #12]
.LBE22272:
.LBE22271:
	ldrb	r5, [fp, #3772]	@ zero_extendqisi2
.LBB22275:
.LBB22273:
	rsb	r3, r3, #0
.LVL10704:
	and	r3, r3, #6
.LVL10705:
	bic	r2, r2, #6
	orr	r3, r2, r3
.LBE22273:
.LBE22275:
	cmp	r5, #0
.LBB22276:
.LBB22274:
	str	r3, [r7, #12]
.LVL10706:
.LBE22274:
.LBE22276:
	beq	.L10351
	ldr	r2, [fp, #3768]
	ldr	r3, [fp, #424]
	cmp	r2, r3
	beq	.L10352
.LVL10707:
.LBB22277:
	ldr	r3, .L10586+64
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L10582
.L10353:
.LBE22277:
	ldr	r0, [fp, #424]
	bl	C3D_BindProgram
.LVL10708:
.L10351:
	mov	r4, r5
.L10352:
	ldrb	r3, [r8, #1616]	@ zero_extendqisi2
	sub	r3, r3, #12
	cmp	r3, #1
	bls	.L10354
.L10356:
	mov	r6, #1
.L10355:
.LVL10709:
.LBB22278:
	mov	r5, #0
.LBB22279:
	add	r7, r10, #20992
	add	r7, r7, #124
.LVL10710:
.L10362:
.LBE22279:
	cmp	r6, #1
	beq	.L10357
.LBB22280:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10711:
	ldrb	r2, [r7, r5]	@ zero_extendqisi2
	mov	r1, #1
	cmp	r2, #0
	movne	r2, #1
	lslne	r2, r2, r5
	cmp	r5, #0
	ldrbeq	r3, [r8, #639]	@ zero_extendqisi2
	mov	r0, #0
	orreq	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10712:
.L10357:
.LBE22280:
	ldrb	r3, [fp, #588]	@ zero_extendqisi2
	ldr	r1, [fp, #3644]
	cmp	r3, #0
	beq	.L10360
.LVL10713:
.LBB22281:
.LBI22281:
.LBB22282:
	ldrb	r3, [fp, #552]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L10360
	ldr	r3, [r10, #112]
	ldr	r2, [r9, #3512]
	add	r3, r3, #8192
	ldr	r3, [r3, #4056]
	cmp	r2, r3
	beq	.L10583
.LVL10714:
.L10360:
.LBE22282:
.LBE22281:
	mov	r0, r10
	ldr	r3, [sp, #64]
	ldr	r2, [fp, #3608]
	bl	drawWithTexture
.LVL10715:
.L10361:
	add	r5, r5, #1
.LVL10716:
	cmp	r6, r5
	bne	.L10362
.LBE22278:
	cmp	r6, #1
	beq	.L10363
	mov	r5, #0
.LVL10717:
	mov	r0, r10
	strb	r5, [r8, #2400]
	bl	applyTexEnv
.LVL10718:
.LBB22283:
.LBI22283:
.LBB22284:
	mov	r1, #1
	ldrb	r2, [r8, #638]	@ zero_extendqisi2
	ldrb	r3, [r8, #637]	@ zero_extendqisi2
	lsl	r2, r2, #2
	orr	r2, r2, r3, lsl r1
	ldrb	r3, [r8, #636]	@ zero_extendqisi2
	mov	r0, r5
	orr	r2, r2, r3
	ldrb	r3, [r8, #639]	@ zero_extendqisi2
	orr	r2, r2, r3, lsl #3
	uxtb	r2, r2
	bl	C3D_DepthTest
.LVL10719:
.L10363:
.LBE22284:
.LBE22283:
	cmp	r4, #0
	beq	.L10267
	ldr	r0, [fp, #3768]
	bl	C3D_BindProgram
.LVL10720:
	b	.L10267
.LVL10721:
.L10583:
.LBB22285:
	mov	r0, #0
	bl	C3D_TexBind
.LVL10722:
	mov	r0, r10
	ldr	r2, [sp, #64]
	ldr	r1, [fp, #3608]
	bl	drawBothEyes
.LVL10723:
	mov	r3, #0
	strb	r3, [r9, #3209]
	b	.L10361
.LVL10724:
.L10354:
.LBE22285:
	ldrb	r3, [r8, #1624]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10356
	ldrb	r3, [r8, #1625]	@ zero_extendqisi2
	cmp	r3, #0
	moveq	r6, #3
	movne	r6, #1
	b	.L10355
.LVL10725:
.L10347:
	ldrb	r3, [r10, #440]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L10348
.LVL10726:
.L10349:
	mov	r3, #0
	b	.L10350
.LVL10727:
.L10582:
.LBB22286:
	mov	r2, #1
	ldr	r0, .L10586+68
	strb	r2, [r3]
	bl	logWarn
.LVL10728:
	b	.L10353
.LVL10729:
.L10561:
.LBE22286:
.LBE22270:
	mov	r0, r10
	ldr	r1, [sp, #64]
	bl	drawMultiBatch
.LVL10730:
	b	.L10267
.LVL10731:
.L10580:
.LBB22287:
.LBB22142:
.LBB22061:
.LBI22061:
.LBB22062:
.LBE22062:
.LBE22061:
	mov	r3, #1
	mov	r1, #0
	mov	r2, r3
	mov	r0, r1
	str	r3, [sp, #4]
.LBB22064:
.LBB22063:
	str	r5, [sp, #272]
.LVL10732:
.LBE22063:
.LBE22064:
	bl	C3D_AlphaBlend
.LVL10733:
	mov	r1, r6
	mov	r0, #0
	bl	C3D_TexBind
.LVL10734:
	b	.L10320
.L10579:
.LBB22065:
	add	r3, r9, #3408
	ldrsb	r3, [r3, #8]
.LBB22066:
.LBB22067:
	mov	r2, #8
.LBE22067:
.LBE22066:
	cmp	r3, #0
	subne	r3, r3, #2
	clzne	r3, r3
.LBB22070:
.LBB22071:
	mov	r4, #1
.LBE22071:
.LBE22070:
	ldrbeq	r3, [r10, #440]	@ zero_extendqisi2
.LBB22074:
.LBB22075:
	ldr	r1, [r6, #12]
.LBE22075:
.LBE22074:
	lsrne	r3, r3, #5
.LVL10735:
.LBB22077:
.LBI22074:
.LBB22076:
	rsb	r3, r3, #0
.LVL10736:
	bic	r1, r1, #6
	and	r3, r3, #6
.LVL10737:
	orr	r3, r1, r3
	str	r3, [r6, #12]
.LVL10738:
.LBE22076:
.LBE22077:
.LBB22078:
.LBI22078:
.LBB22079:
.LBE22079:
.LBE22078:
.LBB22081:
.LBI22070:
.LBB22072:
.LBE22072:
.LBE22081:
	ldrb	r3, [r8, #2412]	@ zero_extendqisi2
	lsl	r3, r3, r2
	orr	r3, r3, #-16777216
.LBB22082:
.LBB22083:
	str	r3, [sp, #324]
.LBE22083:
.LBE22082:
.LBB22085:
.LBB22080:
	ldr	r3, .L10586+72
	str	r3, [sp, #272]
.LBE22080:
.LBE22085:
.LBB22086:
.LBB22073:
	add	r3, sp, #280
	strh	r4, [r3]	@ movhi
.LVL10739:
.LBE22073:
.LBE22086:
.LBB22087:
.LBI22087:
.LBB22088:
.LBE22088:
.LBE22087:
.LBB22091:
.LBB22068:
	add	r3, sp, #300
	strh	r2, [r3]	@ movhi
.LBE22068:
.LBE22091:
.LBB22092:
.LBB22093:
	add	r3, sp, #320
	strh	r2, [r3]	@ movhi
.LBE22093:
.LBE22092:
.LBB22095:
.LBB22089:
	ldr	r3, .L10586+76
.LBE22089:
.LBE22095:
.LBB22096:
.LBB22097:
	add	r2, sp, #292
.LBE22097:
.LBE22096:
.LBB22099:
.LBB22090:
	str	r3, [sp, #284]
.LVL10740:
.LBE22090:
.LBE22099:
.LBB22100:
.LBI22096:
.LBB22098:
	ldr	r3, .L10586+80
	strh	r3, [r2]	@ movhi
.LVL10741:
.LBE22098:
.LBE22100:
.LBB22101:
.LBI22066:
.LBB22069:
.LBE22069:
.LBE22101:
.LBB22102:
.LBI22102:
.LBB22103:
	ldr	r3, .L10586+84
.LBE22103:
.LBE22102:
.LBB22105:
.LBB22106:
	add	r2, sp, #312
.LVL10742:
.LBE22106:
.LBE22105:
.LBB22108:
.LBB22104:
	str	r3, [sp, #304]
.LVL10743:
.LBE22104:
.LBE22108:
.LBB22109:
.LBI22105:
.LBB22107:
	ldr	r3, .L10586+88
	strh	r3, [r2]	@ movhi
.LVL10744:
.LBE22107:
.LBE22109:
.LBB22110:
.LBI22092:
.LBB22094:
.LBE22094:
.LBE22110:
.LBB22111:
.LBI22082:
.LBB22084:
.LBE22084:
.LBE22111:
.LBB22112:
.LBI22112:
.LBB22113:
	ldr	r3, .L10586+4
	str	r3, [sp, #332]
.LVL10745:
.LBE22113:
.LBE22112:
.LBB22114:
.LBI22114:
.LBB22115:
	ldr	r3, .L10586+12
	str	r3, [sp, #340]
.LVL10746:
.LBE22115:
.LBE22114:
	ldr	r3, [sp, #100]
	ldr	r0, [r3, #536]
	bl	C3D_BindProgram
.LVL10747:
	add	r3, r8, #2400
.LBB22116:
.LBB22117:
	mov	lr, #1065353216
.LBE22117:
.LBE22116:
	vldr.32	s15, [r3, #8]
.LBB22128:
.LBB22122:
	vldr.32	s13, .L10586
.LBE22122:
.LBE22128:
	vldr.32	s14, [r3, #4]
.LVL10748:
	ldr	r3, [sp, #100]
.LBB22129:
.LBB22123:
	ldr	r2, .L10586+20
.LBE22123:
.LBE22129:
	add	ip, r3, #540
	ldrsb	r3, [ip]
.LVL10749:
.LBB22130:
.LBI22116:
.LBB22124:
.LBB22118:
.LBI22118:
.LBB22119:
	ldr	r1, .L10586+16
.LBE22119:
.LBE22118:
.LBE22124:
.LBE22130:
	ldrsb	ip, [ip, #1]
.LBB22131:
.LBB22125:
.LBB22121:
.LBB22120:
	strb	r4, [r1, r3]
.LVL10750:
.LBE22120:
.LBE22121:
.LBE22125:
.LBE22131:
	mov	r0, #0
.LBB22132:
.LBB22126:
	add	r3, r2, r3, lsl #4
.LVL10751:
.LBE22126:
.LBE22132:
.LBB22133:
.LBB22134:
.LBB22135:
.LBB22136:
	strb	r4, [r1, ip]
.LBE22136:
.LBE22135:
	add	ip, r2, ip, lsl #4
.LBE22134:
.LBE22133:
	mov	r1, r6
.LBB22140:
.LBB22127:
	vstr.32	s14, [r3, #4]
	vstr.32	s13, [r3]
	str	lr, [r3, #12]	@ float
	str	lr, [r3, #8]	@ float
.LVL10752:
.LBE22127:
.LBE22140:
.LBB22141:
.LBI22133:
.LBB22139:
.LBB22138:
.LBI22135:
.LBB22137:
.LBE22137:
.LBE22138:
	vstr.32	s15, [ip, #4]
	vstr.32	s13, [ip]
	str	lr, [ip, #12]	@ float
	str	lr, [ip, #8]	@ float
.LVL10753:
.LBE22139:
.LBE22141:
	bl	C3D_TexBind
.LVL10754:
	mov	r1, r6
	mov	r0, r4
	bl	C3D_TexBind
.LVL10755:
	mov	r1, r6
	mov	r0, #2
	bl	C3D_TexBind
.LVL10756:
	b	.L10320
.LVL10757:
.L10578:
.LBE22065:
.LBE22142:
.LBE22287:
.LBB22288:
.LBB22014:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10758:
	b	.L10303
.LVL10759:
.L10581:
.LBE22014:
.LBE22288:
.LBB22289:
.LBB22263:
	mov	r0, r10
	ldr	r2, [sp, #64]
	bl	drawBothEyes
.LVL10760:
	b	.L10313
.LVL10761:
.L10371:
.LBE22263:
.LBE22289:
.LBB22290:
.LBB21958:
	mov	r1, #0
	b	.L10223
.LVL10762:
.L10251:
.LBB21953:
.LBB21948:
.LBB21942:
.LBB21935:
	ldr	r3, .L10586+92
	ldm	r3, {r0, r1}
	add	r3, sp, #276
	str	r0, [r6]
	strh	r1, [r3]	@ movhi
	b	.L10249
.L10587:
	.align	2
.L10586:
	.word	0
	.word	983055
	.word	196612
	.word	65537
	.word	C3D_FVUnifDirty
	.word	C3D_FVUnif
	.word	917571
	.word	__C3D_Context
	.word	131074
	.word	196835
	.word	65541
	.word	16711935
	.word	131076
	.word	983042
	.word	196611
	.word	6226015
	.word	logged_.5
	.word	.LC282
	.word	196836
	.word	-16776961
	.word	4069
	.word	-65536
	.word	4067
	.word	.LC277
.LBE21935:
.LBE21942:
.LBE21948:
.LBE21953:
.LBE21958:
.LBE22290:
.LFE437:
	.size	flushBatch, .-flushBatch
presentBottom:
.LVL18830:
.LFB1048:
	@ args = 0, pretend = 0, frame = 72
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, r9, r10, fp, lr}
	vpush.64	{d8, d9, d10}
	add	r5, r0, #12288
	ldr	r10, [r5, #440]
	sub	sp, sp, #84
	cmp	r10, #0
	beq	.L18235
	ldrb	r4, [r5, #3560]	@ zero_extendqisi2
	cmp	r4, #0
	beq	.L18355
.LVL18831:
.L18235:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL18832:
.L18355:
	str	r2, [sp, #8]
.LBB31859:
.LBB31860:
	ldrb	r2, [r5, #3204]	@ zero_extendqisi2
.LVL18833:
	mov	r9, r1
	cmp	r2, #0
	mov	r6, r0
.LBE31860:
.LBE31859:
.LVL18834:
.LBB31909:
.LBI31859:
.LBB31903:
	beq	.L18237
.LVL18835:
	ldr	r0, [r5, #3324]
.LVL18836:
	cmp	r0, #0
	strbeq	r0, [r5, #3204]
	beq	.L18237
	ldr	fp, [r0, #-16]
.LVL18837:
.LBE31903:
.LBE31909:
	vldr.32	s7, [r1, #4]	@ int
.LBB31910:
.LBB31904:
.LBB31861:
	cmp	fp, #0
.LBE31861:
.LBE31904:
.LBE31910:
	vldr.32	s6, [r1, #8]	@ int
.LBB31911:
.LBB31905:
	strb	r4, [r5, #3204]
.LBB31863:
.LVL18838:
	ble	.L18237
.LBE31863:
	vldr.32	s11, .L18363
	vldr.32	s18, .L18363+4
	vmov.f32	s8, s11
	vmov.f32	s10, s18
	add	r0, r0, #20
	add	r8, sp, #64
	add	r7, sp, #48
.LVL18839:
.L18239:
.LBB31864:
.LBB31862:
	add	r1, r0, #16
	stm	sp, {r7, r8}
	add	r3, sp, #44
	add	r2, sp, #40
	bl	recOpBounds
.LVL18840:
	vldr.32	s12, [sp, #40]
.LVL18841:
	vldr.32	s13, [sp, #44]
	vcmpe.f32	s12, s10
	vldr.32	s14, [sp, #48]
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s13, s18
	vldr.32	s15, [sp, #64]
	vmovle.f32	s10, s12
.LVL18842:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s8, s14
	vmovle.f32	s18, s13
.LVL18843:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s11, s15
	vmovle.f32	s8, s14
.LVL18844:
	vmrs	APSR_nzcv, FPSCR
.LBE31862:
	add	r4, r4, #1
.LVL18845:
	vmovle.f32	s11, s15
.LVL18846:
	cmp	fp, r4
	add	r0, r0, #72
	bne	.L18239
.LBE31864:
.LVL18847:
	vldr.32	s13, .L18363+8
	vcmpe.f32	s10, #0
	vcvt.f32.s32	s15, s7
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s18, s13
	vcvt.f32.s32	s14, s6
	vmovle.f32	s10, s13
.LVL18848:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s15, s8
	vmovle.f32	s18, s13
.LVL18849:
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s14, s11
	vmovle.f32	s8, s15
.LVL18850:
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s11, s14
.LVL18851:
	vcmpe.f32	s18, s11
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s10, s8
	movge	r2, #1
	movlt	r2, #0
	vmrs	APSR_nzcv, FPSCR
	orrge	r2, r2, #1
	cmp	r2, #0
	bne	.L18237
.LVL18852:
	vsub.f32	s14, s8, s10
	vldr.32	s13, .L18363+12
	vcmpe.f32	s14, s13
	vmrs	APSR_nzcv, FPSCR
	ble	.L18348
	vldr.32	s13, .L18363+44
	vdiv.f32	s16, s13, s14
.LVL18853:
.L18247:
	vsub.f32	s11, s11, s18
.LVL18854:
	vldr.32	s14, .L18363+48
	vmul.f32	s13, s11, s16
	vcmpe.f32	s13, s14
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s19, s13
	vdivgt.f32	s16, s14, s11
.LVL18855:
	vmulgt.f32	s19, s11, s16
.L18249:
	vldr.32	s13, .L18363+44
	vmov.f32	s0, s13
	vldr.32	s14, .L18363+40
	vmls.f32	s0, s15, s16
	vmul.f32	s0, s0, s14
	vstr.32	s8, [sp, #12]	@ int
	vstr.32	s10, [sp, #8]	@ int
.LVL18856:
	vstr.32	s13, [sp, #16]	@ int
	bl	floorf
.LVL18857:
	vldr.32	s10, [sp, #8]	@ int
	vmul.f32	s14, s10, s16
	vadd.f32	s15, s0, s14
	vcmpe.f32	s15, #0
	vmrs	APSR_nzcv, FPSCR
	vmov.f32	s17, s0
.LVL18858:
	vldr.32	s8, [sp, #12]	@ int
	bmi	.L18251
	vmov.f32	s15, s0
	vldr.32	s13, [sp, #16]	@ int
	vmla.f32	s15, s8, s16
	vcmpe.f32	s15, s13
	vmrs	APSR_nzcv, FPSCR
	bgt	.L18251
.LVL18859:
.L18252:
	vmul.f32	s0, s18, s16
	bl	floorf
.LVL18860:
	ldrb	r9, [r5, #3480]	@ zero_extendqisi2
.LVL18861:
	vmov.f32	s18, s0
.LVL18862:
	cmp	r9, #0
	vldr.32	s15, .L18363+48
	bne	.L18356
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L18363+40
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL18863:
.LBB31865:
.LBB31866:
	mov	r2, #1
	mov	r3, #2
.LBE31866:
.LBE31865:
	add	r1, r5, #3488
	vstr.32	s0, [r1]
.LBB31869:
.LBB31867:
	mov	r0, r6
	strb	r2, [r5, #3480]
	strb	r9, [r5, #2932]
	strb	r3, [r5, #2956]
.LBE31867:
.LBE31869:
	vsub.f32	s18, s0, s18
.LVL18864:
.LBB31870:
.LBI31865:
.LBB31868:
	bl	applyBottomBacklight
.LVL18865:
.LBE31868:
.LBE31870:
	ldr	r10, [r5, #440]
.L18296:
	ldr	r2, [r5, #3500]
	sub	r1, r2, #1
	cmp	r1, #59
	bhi	.L18256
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
.L18256:
	mov	r2, #18
	mov	r3, #0
	str	r2, [r5, #3484]
	ldr	r2, [r5, #3492]
	str	r3, [r5, #3500]
	add	r2, r2, #1
	str	r2, [r5, #3492]
.LVL18866:
.LBB31871:
.LBI31871:
.LBB31872:
	mov	r1, #3
	mov	r2, #255
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL18867:
.LBE31872:
.LBE31871:
.LBB31873:
.LBI31873:
.LBB31874:
	add	r3, r6, #16384
	str	r3, [sp, #8]
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18258
.LVL18868:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18869:
.L18258:
.LBE31874:
.LBE31873:
	mov	r0, r6
	bl	copyState
.LVL18870:
	mov	r0, r6
	bl	screenProjection
.LVL18871:
	mov	r9, #1
	mov	r3, #7
	mov	r1, #0
	mov	r2, #6
	mov	r0, r1
	str	r3, [sp, #4]
	str	r9, [sp]
	bl	C3D_AlphaBlend
.LVL18872:
	mov	r1, #0
	mov	r10, r1
.LBB31875:
	mov	fp, r10
.LVL18873:
.LBE31875:
	add	r3, r6, #20480
	ldrb	ip, [r3, #1616]	@ zero_extendqisi2
	add	r2, r6, #24576
	add	r0, r6, #28672
	str	ip, [sp, #24]
.LVL18874:
	ldrb	ip, [r2, #1464]	@ zero_extendqisi2
	strb	r1, [r3, #1616]
	strb	r1, [r2, #1464]
	str	r1, [r0, #544]
	ldr	r1, [sp, #8]
	str	ip, [sp, #28]
.LVL18875:
	strb	r9, [r1, #3416]
.LBB31891:
.LVL18876:
	str	r3, [sp, #32]
	str	r2, [sp, #36]
.LVL18877:
.L18270:
.LBB31876:
	mov	r0, r7
	mov	r1, r8
	ldr	r2, [r5, #3324]
	add	r9, r2, r10
.LVL18878:
.LBB31877:
	add	r3, r9, #20
	add	ip, r9, #36
.LVL18879:
.L18259:
	vldmia.32	r3!, {s15}
	vmov.f32	s14, s17
	vldr.32	s13, [r3, #12]
	vmla.f32	s14, s16, s15
	vmov.f32	s15, s18
	vmla.f32	s15, s16, s13
	cmp	r3, ip
	vstmia.32	r0!, {s14}
	vstmia.32	r1!, {s15}
	bne	.L18259
.LBE31877:
.LVL18880:
.LBB31878:
.LBI31878:
.LBB31879:
	vldr.32	s14, [r9, #20]
	vldr.32	s15, [r9, #32]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18260
	vldr.32	s14, [r9, #24]
	vldr.32	s15, [r9, #28]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18260
	vldr.32	s14, [r9, #36]
	vldr.32	s15, [r9, #40]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18260
	vldr.32	s14, [r9, #44]
	vldr.32	s15, [r9, #48]
	vcmp.f32	s14, s15
	vmrs	APSR_nzcv, FPSCR
	bne	.L18260
.LVL18881:
.LBE31879:
.LBE31878:
.LBB31880:
	vldr.32	s14, [sp, #64]
	vldr.32	s15, [sp, #52]
	vldr.32	s13, [sp, #76]
	vldr.32	s0, [sp, #48]
	vsub.f32	s20, s13, s14
	vsub.f32	s19, s15, s0
.LVL18882:
	vstr.32	s14, [sp, #12]	@ int
	bl	roundf
.LVL18883:
	vstr.32	s0, [sp, #20]	@ int
.LVL18884:
	vldr.32	s0, [sp, #12]
	bl	roundf
.LVL18885:
	vstr.32	s0, [sp, #16]	@ int
.LVL18886:
	vmov.f32	s0, s19
	bl	roundf
.LVL18887:
	vmov.f32	s15, s0
	vsub.f32	s13, s19, s15
	vldr.32	s21, .L18363+16
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s15, s19
	vmov.f32	s0, s20
	vstr.32	s15, [sp, #12]	@ int
.LVL18888:
	bl	roundf
.LVL18889:
	vsub.f32	s13, s20, s0
	vabs.f32	s13, s13
	vcmpe.f32	s21, s13
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s12, [sp, #20]	@ int
	vldr.32	s14, [sp, #16]	@ int
	vldr.32	s15, [sp, #12]	@ int
	vmovle.f32	s0, s20
.LVL18890:
	vadd.f32	s15, s12, s15
	vstr.32	s14, [sp, #68]
	vstr.32	s14, [sp, #64]
	vadd.f32	s14, s14, s0
	vstr.32	s12, [sp, #60]
	b	.L18364
.L18365:
	.align	2
.L18363:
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
.L18364:
	vstr.32	s12, [sp, #48]
	vstr.32	s15, [sp, #56]
	vstr.32	s15, [sp, #52]
	vstr.32	s14, [sp, #76]
	vstr.32	s14, [sp, #72]
.LVL18891:
.L18260:
.LBE31880:
	ldr	r1, [r9]
	cmp	r1, #-2147483648
	beq	.L18357
.LVL18892:
.LBB31881:
.LBI31881:
.LBB31882:
.LBE31882:
.LBE31881:
	ldr	r3, .L18363+20
.LBB31884:
.LBB31883:
	sub	r0, r1, #-2147483647
.LBE31883:
.LBE31884:
	cmp	r0, r3
	bls	.L18358
	cmp	r1, #0
	blt	.L18266
	add	r0, r6, #728
	bl	CtrTextures_acquire
.LVL18893:
	mov	r1, r0
.LVL18894:
.L18267:
	cmp	r1, #0
	beq	.L18264
	vldr.32	s15, [sp, #48]
	vldr.32	s14, [sp, #52]
	vsub.f32	s14, s14, s15
	vldr.32	s2, [r9, #12]
	vcmp.f32	s14, #0
	vldr.32	s0, [r9, #4]
	vmrs	APSR_nzcv, FPSCR
	vsub.f32	s15, s2, s0
	vdivne.f32	s15, s15, s14
.LVL18895:
	vldr.32	s14, .L18363+24
	vabs.f32	s15, s15
.LVL18896:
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
.LVL18897:
	cmp	r0, r3
	beq	.L18269
	mov	r0, r6
	str	r1, [sp, #12]
	str	r3, [sp, #16]
	bl	flushBatch
.LVL18898:
	ldr	r2, [sp, #8]
	ldr	r3, [sp, #16]
	ldr	r1, [sp, #12]
	strb	r3, [r2, #3416]
	vldr.32	s0, [r9, #4]
	vldr.32	s2, [r9, #12]
.LVL18899:
.L18269:
	add	r2, r9, #52
	vldr.32	s3, [r9, #16]
	vldr.32	s1, [r9, #8]
	mov	r3, r8
	str	r2, [sp]
	mov	r0, r6
	mov	r2, r7
	bl	emitPageTiles
.LVL18900:
.L18264:
.LBE31876:
	add	fp, fp, #1
.LVL18901:
	cmp	r4, fp
	add	r10, r10, #72
	bne	.L18270
.LBE31891:
	ldr	r3, [sp, #32]
	ldr	r2, [sp, #36]
	mov	r0, r6
	str	r3, [sp, #16]
	str	r2, [sp, #12]
	bl	flushBatch
.LVL18902:
	mov	r1, #0
	ldr	r3, [sp, #8]
	ldr	r2, [sp, #24]
	strb	r1, [r3, #3416]
	ldr	r3, [sp, #16]
	strb	r2, [r3, #1616]
	ldr	r3, [sp, #28]
	ldr	r2, [sp, #12]
	strb	r3, [r2, #1464]
.LBE31905:
.LBE31911:
	add	sp, sp, #84
	@ sp needed
	vldm	sp!, {d8-d10}
.LVL18903:
	pop	{r4, r5, r6, r7, r8, r9, r10, fp, pc}
.LVL18904:
.L18237:
.LBB31912:
.LBB31906:
	ldr	r2, [r5, #3500]
	cmp	r2, #60
	addle	r2, r2, #1
	strle	r2, [r5, #3500]
	ldrb	r2, [r5, #3480]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18242
	ldrb	r2, [r5, #469]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18243
	add	r0, r6, #15232
	ldr	r1, [r6, #112]
	add	r0, r0, #32
	bl	CtrDlglinger_noHold
.LVL18905:
	cmp	r0, #0
	beq	.L18353
	ldr	r3, [r5, #3484]
	sub	r3, r3, #1
	cmp	r3, #0
	str	r3, [r5, #3484]
	ldrgt	r3, [r5, #3496]
	addgt	r3, r3, #1
	strgt	r3, [r5, #3496]
.LVL18906:
	bgt	.L18235
.LVL18907:
.L18353:
.LBB31892:
.LBB31893:
	ldr	r10, [r5, #440]
.L18243:
.LBE31893:
.LBE31892:
.LVL18908:
.LBB31901:
.LBI31892:
.LBB31900:
	mov	r3, #0
.LBB31894:
.LBB31895:
	mov	r2, #255
.LBE31895:
.LBE31894:
	strb	r3, [r5, #3480]
	strb	r3, [r5, #2932]
	strb	r3, [r5, #2956]
.LVL18909:
.LBB31897:
.LBI31894:
.LBB31896:
	mov	r1, #3
	add	r0, r10, #8
	bl	CtrBoxcache_frameBufClear
.LVL18910:
.LBE31896:
.LBE31897:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	sub	r3, r3, #1
	cmp	r3, #1
	bhi	.L18246
.LVL18911:
.LBB31898:
.LBI31898:
.LBB31899:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	beq	.L18246
.LVL18912:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18913:
.L18246:
.LBE31899:
.LBE31898:
	mov	r0, r6
	bl	applyBottomBacklight
.LVL18914:
.LBE31900:
.LBE31901:
.L18242:
.LBE31906:
.LBE31912:
	ldrb	r3, [r5, #468]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18235
.LBB31913:
.LBB31914:
	ldrb	r3, [r5, #2501]	@ zero_extendqisi2
.LBE31914:
.LBE31913:
	ldrb	r8, [r5, #2932]	@ zero_extendqisi2
.LVL18915:
.LBB31923:
.LBI31913:
.LBB31915:
	cmp	r3, #0
	beq	.L18359
	ldrb	r3, [r5, #2520]	@ zero_extendqisi2
.LBE31915:
.LBE31923:
	ldr	r7, [r9, #4]
.LBB31924:
.LBB31916:
	cmp	r3, #0
	add	r3, r6, #14784
.LBE31916:
.LBE31924:
	ldr	r4, [r9, #8]
.LBB31925:
.LBB31917:
	add	fp, r3, #8
.LVL18916:
	bne	.L18360
	cmp	r8, #0
	beq	.L18276
	add	r2, r6, #20480
	ldr	r2, [r2, #348]
	ldr	r1, [r5, #2952]
	sub	r2, r2, r1
	cmp	r2, #600
	bcc	.L18277
.L18276:
	vldr.32	s16, [r3, #8]
.LVL18917:
.L18275:
	vldr.32	s14, .L18363+28
	vldr.32	s11, [fp, #12]
	vldr.32	s17, [fp, #8]
	vldr.32	s15, .L18363+32
	vsub.f32	s13, s14, s16
	vldr.32	s12, [fp, #4]
	vadd.f32	s17, s17, s14
	vadd.f32	s15, s11, s15
	vadd.f32	s13, s13, s17
	vsub.f32	s15, s15, s12
	vldr.32	s1, .L18363+48
	vldr.32	s0, .L18363+44
	vsub.f32	s10, s12, s14
	vdiv.f32	s0, s0, s13
	vdiv.f32	s1, s1, s15
	vsub.f32	s16, s16, s14
.LVL18918:
	vstr.32	s10, [sp, #12]	@ int
.LVL18919:
	vadd.f32	s18, s11, s14
.LVL18920:
	bl	fminf
.LVL18921:
	vldr.32	s14, .L18363+36
.LVL18922:
	vcmpe.f32	s0, s14
	vmrs	APSR_nzcv, FPSCR
	vldr.32	s10, [sp, #12]	@ int
	bgt	.L18278
	vldr.32	s14, .L18363+40
	vcmpe.f32	s14, s0
	vmrs	APSR_nzcv, FPSCR
	vmovle.f32	s14, s0
.L18278:
.LVL18923:
	cmp	r8, #0
	beq	.L18354
.LVL18924:
	add	r3, r5, #2928
	vldr.32	s15, [r3, #12]
	vcmpe.f32	s17, s15
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18354
	add	r10, r6, #15232
	vldr.32	s6, .L18363+44
	vldr.32	s7, [r10, #4]
	vdiv.f32	s12, s6, s7
	vadd.f32	s9, s12, s15
	vcmpe.f32	s16, s9
	vmrs	APSR_nzcv, FPSCR
	bgt	.L18279
	vldr.32	s13, [r10]
	vcmpe.f32	s18, s13
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18279
	vldr.32	s5, .L18363+48
	vdiv.f32	s11, s5, s7
	vadd.f32	s8, s11, s13
	vcmpe.f32	s10, s8
	vmrs	APSR_nzcv, FPSCR
	bgt	.L18279
.LVL18925:
	vcmpe.f32	s7, s14
	vmrs	APSR_nzcv, FPSCR
	ble	.L18281
	vdiv.f32	s12, s6, s14
	vdiv.f32	s11, s5, s14
	vstr.32	s14, [r10, #4]
.LVL18926:
	vadd.f32	s9, s15, s12
	vadd.f32	s8, s13, s11
.LVL18927:
.L18281:
	vcmpe.f32	s17, s9
	mov	r3, #45
	vmrs	APSR_nzcv, FPSCR
	str	r3, [r5, #2936]
.LVL18928:
	vsubgt.f32	s15, s17, s12
	addgt	r3, r5, #2928
	vstrgt.32	s15, [r3, #12]
.L18282:
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	addmi	r3, r5, #2928
	vmovmi.f32	s15, s16
	vstrmi.32	s16, [r3, #12]
.L18284:
	vcmpe.f32	s18, s8
	vmrs	APSR_nzcv, FPSCR
	vsubgt.f32	s13, s18, s11
	vstrgt.32	s13, [r10]
.LVL18929:
.L18286:
	vcmpe.f32	s10, s13
	vmrs	APSR_nzcv, FPSCR
	vstrmi.32	s10, [r10]
	vmovmi.f32	s13, s10
.L18288:
	vmov	s14, r7	@ int
.LVL18930:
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
.LVL18931:
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18302
	bl	floorf
.LVL18932:
	vmov.f32	s17, s0
.LVL18933:
.L18290:
	vcmpe.f32	s16, #0
	vmrs	APSR_nzcv, FPSCR
	bmi	.L18303
	vmov.f32	s0, s16
	bl	floorf
.LVL18934:
.L18291:
.LBE31917:
.LBE31925:
.LBB31926:
.LBB31927:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
.LBE31927:
.LBE31926:
.LBB31930:
.LBB31918:
	add	r3, r5, #2928
	vstr.32	s17, [r3, #12]
	vstr.32	s0, [r10]
.LBE31918:
.LBE31930:
.LVL18935:
.LBB31931:
.LBI31926:
.LBB31928:
	beq	.L18293
.LVL18936:
.L18292:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18937:
.L18293:
.LBE31928:
.LBE31931:
	mov	r3, #0
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	cmp	r1, #0
	orrle	r8, r8, #1
.LVL18938:
	cmp	r8, #0
	beq	.L18235
.L18297:
	mov	r3, #1
	add	r2, r6, #15232
	lsl	r3, r3, r1
	vldr.32	s14, [r2, #4]
	vldr.32	s13, .L18366
	vmov	s15, r3	@ int
	vcmpe.f32	s14, s13
	vcvt.f32.s32	s15, s15
.LVL18939:
	add	r5, r5, #2928
	vmrs	APSR_nzcv, FPSCR
	vmul.f32	s14, s15, s14
.LVL18940:
	vldr.32	s0, [r5, #12]
	vldr.32	s5, .L18366+4
	vldr.32	s1, [r2]
	vldr.32	s3, .L18366+8
	vldr.32	s2, .L18366+12
	ldr	r2, .L18366+28
.LVL18941:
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
.LVL18942:
	b	.L18235
.LVL18943:
.L18251:
.LBB31932:
.LBB31907:
	vsub.f32	s10, s10, s8
	vldr.32	s15, .L18366+12
	vldr.32	s13, .L18366+16
	vmla.f32	s15, s10, s16
	vnmls.f32	s14, s15, s13
	vmov.f32	s0, s14
.LVL18944:
	bl	floorf
.LVL18945:
	vmov.f32	s17, s0
.LVL18946:
	b	.L18252
.LVL18947:
.L18358:
.LBB31902:
.LBB31890:
.LBB31885:
	ldr	r3, .L18366+32
	ldrb	r3, [r3]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18264
	mov	r3, #1
	ldr	r2, .L18366+32
	ldr	r0, .L18366+36
	strb	r3, [r2]
	bl	logWarn
.LVL18948:
	b	.L18264
.L18266:
.LBE31885:
	sxth	r1, r1
	mov	r0, r6
	bl	surfaceSpritePage
.LVL18949:
	mov	r1, r0
	b	.L18267
.L18357:
.LVL18950:
.LBB31886:
.LBI31886:
.LBB31887:
	vldr.32	s3, .L18366+16
.LBE31887:
.LBE31886:
	add	r2, r9, #52
.LVL18951:
.LBB31889:
.LBB31888:
	add	r1, r6, #15808
	str	r2, [sp]
	mov	r3, r8
	mov	r2, r7
.LVL18952:
	mov	r0, r6
	vmov.f32	s2, s3
	vmov.f32	s1, s3
	vmov.f32	s0, s3
	add	r1, r1, #56
	bl	emitQuad
.LVL18953:
.LBE31888:
.LBE31889:
	b	.L18264
.LVL18954:
.L18356:
.LBE31890:
.LBE31902:
	add	r9, r5, #3488
	vldr.32	s14, [r9]
	vadd.f32	s13, s14, s19
	vcmpe.f32	s13, s15
	vmrs	APSR_nzcv, FPSCR
	ble	.L18361
	vsub.f32	s15, s15, s19
	vldr.32	s0, .L18366+16
	vmul.f32	s0, s15, s0
	bl	floorf
.LVL18955:
	vstr.32	s0, [r9]
	vsub.f32	s18, s0, s18
.LVL18956:
	b	.L18296
.LVL18957:
.L18348:
	vldr.32	s16, .L18366+16
	b	.L18247
.LVL18958:
.L18360:
.LBE31907:
.LBE31932:
.LBB31933:
.LBB31919:
	add	fp, r3, #28
.LVL18959:
	add	r3, r6, #20480
	ldr	r3, [r3, #348]
	str	r3, [r5, #2952]
	add	r3, r5, #2512
	vldr.32	s16, [r3, #12]
	b	.L18275
.LVL18960:
.L18361:
.LBE31919:
.LBE31933:
.LBB31934:
.LBB31908:
	vsub.f32	s18, s14, s0
.LVL18961:
	b	.L18296
.LVL18962:
.L18354:
	add	r10, r6, #15232
.L18279:
.LVL18963:
.LBE31908:
.LBE31934:
.LBB31935:
.LBB31920:
	mov	r3, #1
	vldr.32	s11, .L18366+12
	vldr.32	s15, .L18366+8
	strb	r3, [r5, #2932]
	vstr.32	s14, [r10, #4]
	vldr.32	s13, .L18366+20
	vdiv.f32	s12, s11, s14
	vdiv.f32	s11, s15, s14
	vldr.32	s15, [fp]
	vsub.f32	s15, s15, s13
	add	r3, r5, #2928
	vstr.32	s15, [r3, #12]
	vldr.32	s8, .L18366+24
	vldr.32	s13, [fp, #4]
	vsub.f32	s13, s13, s8
	vadd.f32	s9, s15, s12
	vstr.32	s13, [r10]
	vadd.f32	s8, s13, s11
	b	.L18281
.LVL18964:
.L18359:
	cmp	r8, #0
	beq	.L18272
	ldr	r2, [r5, #2936]
	sub	r2, r2, #1
	cmp	r2, #0
	str	r2, [r5, #2936]
.LVL18965:
	strble	r3, [r5, #2932]
	ble	.L18272
.L18273:
.LVL18966:
.LBE31920:
.LBE31935:
.LBB31936:
.LBB31929:
	add	r3, r6, #16384
	ldrb	r3, [r3, #3580]	@ zero_extendqisi2
	cmp	r3, #0
	bne	.L18292
.LVL18967:
.LBE31929:
.LBE31936:
	strb	r3, [r5, #2956]
	ldr	r3, [r5, #2960]
	add	r3, r3, #1
	str	r3, [r5, #2960]
	ldr	r1, [r9, #100]
	b	.L18297
.LVL18968:
.L18272:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
	cmp	r3, #1
	bls	.L18362
	ldr	r3, [r5, #2968]
	add	r3, r3, #1
	str	r3, [r5, #2968]
	b	.L18235
.LVL18969:
.L18303:
.LBB31937:
.LBB31921:
	vldr.32	s0, .L18366+4
	b	.L18291
.LVL18970:
.L18302:
	vldr.32	s17, .L18366+4
.LVL18971:
	b	.L18290
.LVL18972:
.L18362:
.LBE31921:
.LBE31937:
.LBB31938:
.LBI31938:
.LBB31939:
	add	r2, r6, #16384
	ldrb	r2, [r2, #3580]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18295
.LVL18973:
	mvn	r2, #0
	mov	r0, r6
	ldr	r1, [r5, #440]
	bl	bindTarget.part.0
.LVL18974:
.LBE31939:
.LBE31938:
	ldrb	r3, [r5, #2956]	@ zero_extendqisi2
.LVL18975:
.L18295:
	ldr	r2, [r5, #2964]
	add	r3, r3, #1
	add	r2, r2, #1
	strb	r3, [r5, #2956]
	str	r2, [r5, #2964]
	b	.L18235
.LVL18976:
.L18277:
.LBB31940:
.LBB31922:
	mov	r3, #45
	str	r3, [r5, #2936]
	b	.L18273
.L18367:
	.align	2
.L18366:
	.word	1065353216
	.word	0
	.word	1131413504
	.word	1134559232
	.word	1056964608
	.word	1113587712
	.word	1105199104
	.word	.LC10
	.word	logged_.89
	.word	.LC443
.LBE31922:
.LBE31940:
.LFE1048:
	.size	presentBottom, .-presentBottom
