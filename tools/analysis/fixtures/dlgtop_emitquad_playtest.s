@@ o3ds ordinary
emitQuad:
.LVL18105:
.LFB489:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL18106:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL18107:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L18012
.LVL18108:
.L17990:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L17992
	mov	r0, r5
.LVL18109:
	bl	transparentDrawIsNoop
.LVL18110:
	cmp	r0, #0
	bne	.L17989
.L17992:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L17993
	mov	r0, r5
	bl	recordingSurface
.LVL18111:
	cmp	r0, #0
	beq	.L17995
.LBB31683:
	ldr	r3, .L18017+12
	ldrb	r2, [r3, #2031]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18013
.LVL18112:
.L17989:
.LBE31683:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL18113:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL18114:
.L17993:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL18115:
	cmp	r0, #0
	bne	.L17989
	mov	r0, r5
	bl	recordingSurface
.LVL18116:
	subs	r1, r0, #0
	beq	.L17995
	vldr.32	s3, .L18017
.LVL18117:
	mov	r3, r7
	mov	r0, r5
.LVL18118:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL18119:
	vmov.f32	s1, s3
.LVL18120:
	vmov.f32	s0, s3
.LVL18121:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL18122:
	b	.L17989
.LVL18123:
.L17995:
	vldr.32	s15, .L18017+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L18014
.L17996:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL18124:
	mov	r2, #6
	bl	reserveBatch
.LVL18125:
	subs	r3, r0, #0
	beq	.L17989
.LBB31684:
.LBI31684:
.LBB31685:
	ldr	r2, .L18017+16
	ldrb	r2, [r2, #4]	@ zero_extendqisi2
.LBE31685:
.LBE31684:
	tst	r2, #1
	bne	.L18015
.LVL18126:
.L17997:
	add	r5, r5, #12288
.LVL18127:
	ldr	r2, [r5, #584]	@ float
.LVL18128:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL18129:
	ldr	r0, [r4]	@ unaligned
.LVL18130:
.LBB31686:
.LBI31686:
.LBB31687:
	vstr.32	s18, [r3, #12]
.LVL18131:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL18132:
.LBE31687:
.LBE31686:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL18133:
	ldr	lr, [r4, #4]	@ unaligned
.LVL18134:
.LBB31688:
.LBI31688:
.LBB31689:
	vstr.32	s19, [r3, #36]
.LVL18135:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL18136:
.LBE31689:
.LBE31688:
	ldr	ip, [r6, #8]	@ float
.LVL18137:
	ldr	lr, [r7, #8]	@ float
.LVL18138:
	ldr	r1, [r4, #8]	@ unaligned
.LVL18139:
.LBB31690:
.LBI31690:
.LBB31691:
	vstr.32	s19, [r3, #60]
.LVL18140:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE31691:
.LBE31690:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL18141:
.LBB31693:
.LBB31692:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL18142:
.LBE31692:
.LBE31693:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L18016
	ldr	lr, [r6]	@ float
.LVL18143:
	ldr	r4, [r7]	@ float
.LVL18144:
.LBB31694:
.LBI31694:
.LBB31695:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL18145:
.LBE31695:
.LBE31694:
	ldr	r0, [r6, #8]	@ float
.LVL18146:
	ldr	lr, [r7, #8]	@ float
.LVL18147:
.LBB31696:
.LBI31696:
.LBB31697:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL18148:
.LBE31697:
.LBE31696:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL18149:
.LBB31698:
.LBI31698:
.LBB31699:
	vstr.32	s18, [r3, #132]
.LVL18150:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL18151:
.LBE31699:
.LBE31698:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL18152:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL18153:
.L18012:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17990
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17990
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL18154:
	cmp	r1, #0
	bne	.L17990
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL18155:
	b	.L17989
.LVL18156:
.L18014:
	vldr.32	s15, .L18017+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L17996
.LVL18157:
.L18016:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL18158:
.LBB31700:
.LBI31700:
.LBB31701:
	vstr.32	s18, [r3, #84]
.LVL18159:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL18160:
.LBE31701:
.LBE31700:
	b	.L17989
.LVL18161:
.L18015:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL18162:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL18163:
	ldr	r3, [sp, #12]
	b	.L17997
.LVL18164:
.L18013:
.LBB31702:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L18017+20
.LVL18165:
	strb	r2, [r3, #2031]
.LBE31702:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL18166:
.LBB31703:
	b	logWarn
.LVL18167:
.L18018:
	.align	2
.L18017:
	.word	0
	.word	981467136
	.word	1065353216
	.word	.LANCHOR21
	.word	.LANCHOR5
	.word	.LC448
.LBE31703:
.LFE489:
	.size	emitQuad, .-emitQuad
@@ o3ds helper
emitQuad:
.LVL18782:
.LFB489:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL18783:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL18784:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L18912
.LVL18785:
.L18890:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L18892
	mov	r0, r5
.LVL18786:
	bl	transparentDrawIsNoop
.LVL18787:
	cmp	r0, #0
	bne	.L18889
.L18892:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L18893
	mov	r0, r5
	bl	recordingSurface
.LVL18788:
	cmp	r0, #0
	beq	.L18895
.LBB32228:
	ldr	r3, .L18917+12
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L18913
.LVL18789:
.L18889:
.LBE32228:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL18790:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL18791:
.L18893:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL18792:
	cmp	r0, #0
	bne	.L18889
	mov	r0, r5
	bl	recordingSurface
.LVL18793:
	subs	r1, r0, #0
	beq	.L18895
	vldr.32	s3, .L18917
.LVL18794:
	mov	r3, r7
	mov	r0, r5
.LVL18795:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL18796:
	vmov.f32	s1, s3
.LVL18797:
	vmov.f32	s0, s3
.LVL18798:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL18799:
	b	.L18889
.LVL18800:
.L18895:
	vldr.32	s15, .L18917+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L18914
.L18896:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL18801:
	mov	r2, #6
	bl	reserveBatch
.LVL18802:
	subs	r3, r0, #0
	beq	.L18889
.LBB32229:
.LBI32229:
.LBB32230:
	ldr	r2, .L18917+16
	ldrb	r2, [r2]	@ zero_extendqisi2
.LBE32230:
.LBE32229:
	tst	r2, #1
	bne	.L18915
.LVL18803:
.L18897:
	add	r5, r5, #12288
.LVL18804:
	ldr	r2, [r5, #584]	@ float
.LVL18805:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL18806:
	ldr	r0, [r4]	@ unaligned
.LVL18807:
.LBB32231:
.LBI32231:
.LBB32232:
	vstr.32	s18, [r3, #12]
.LVL18808:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL18809:
.LBE32232:
.LBE32231:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL18810:
	ldr	lr, [r4, #4]	@ unaligned
.LVL18811:
.LBB32233:
.LBI32233:
.LBB32234:
	vstr.32	s19, [r3, #36]
.LVL18812:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL18813:
.LBE32234:
.LBE32233:
	ldr	ip, [r6, #8]	@ float
.LVL18814:
	ldr	lr, [r7, #8]	@ float
.LVL18815:
	ldr	r1, [r4, #8]	@ unaligned
.LVL18816:
.LBB32235:
.LBI32235:
.LBB32236:
	vstr.32	s19, [r3, #60]
.LVL18817:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE32236:
.LBE32235:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL18818:
.LBB32238:
.LBB32237:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL18819:
.LBE32237:
.LBE32238:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L18916
	ldr	lr, [r6]	@ float
.LVL18820:
	ldr	r4, [r7]	@ float
.LVL18821:
.LBB32239:
.LBI32239:
.LBB32240:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL18822:
.LBE32240:
.LBE32239:
	ldr	r0, [r6, #8]	@ float
.LVL18823:
	ldr	lr, [r7, #8]	@ float
.LVL18824:
.LBB32241:
.LBI32241:
.LBB32242:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL18825:
.LBE32242:
.LBE32241:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL18826:
.LBB32243:
.LBI32243:
.LBB32244:
	vstr.32	s18, [r3, #132]
.LVL18827:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL18828:
.LBE32244:
.LBE32243:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL18829:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL18830:
.L18912:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L18890
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L18890
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL18831:
	cmp	r1, #0
	bne	.L18890
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL18832:
	b	.L18889
.LVL18833:
.L18914:
	vldr.32	s15, .L18917+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L18896
.LVL18834:
.L18916:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL18835:
.LBB32245:
.LBI32245:
.LBB32246:
	vstr.32	s18, [r3, #84]
.LVL18836:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL18837:
.LBE32246:
.LBE32245:
	b	.L18889
.LVL18838:
.L18915:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL18839:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL18840:
	ldr	r3, [sp, #12]
	b	.L18897
.LVL18841:
.L18913:
.LBB32247:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L18917+20
.LVL18842:
	strb	r2, [r3]
.LBE32247:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL18843:
.LBB32248:
	b	logWarn
.LVL18844:
.L18918:
	.align	2
.L18917:
	.word	0
	.word	981467136
	.word	1065353216
	.word	logged_.27
	.word	shopTrace
	.word	.LC448
.LBE32248:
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
.LVL16896:
.LFB489:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL16897:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL16898:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L16846
.LVL16899:
.L16824:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L16826
	mov	r0, r5
.LVL16900:
	bl	transparentDrawIsNoop
.LVL16901:
	cmp	r0, #0
	bne	.L16823
.L16826:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L16827
	mov	r0, r5
	bl	recordingSurface
.LVL16902:
	cmp	r0, #0
	beq	.L16829
.LBB29639:
	ldr	r3, .L16851+12
	ldrb	r2, [r3, #1947]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L16847
.LVL16903:
.L16823:
.LBE29639:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL16904:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL16905:
.L16827:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL16906:
	cmp	r0, #0
	bne	.L16823
	mov	r0, r5
	bl	recordingSurface
.LVL16907:
	subs	r1, r0, #0
	beq	.L16829
	vldr.32	s3, .L16851
.LVL16908:
	mov	r3, r7
	mov	r0, r5
.LVL16909:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL16910:
	vmov.f32	s1, s3
.LVL16911:
	vmov.f32	s0, s3
.LVL16912:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL16913:
	b	.L16823
.LVL16914:
.L16829:
	vldr.32	s15, .L16851+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L16848
.L16830:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL16915:
	mov	r2, #6
	bl	reserveBatch
.LVL16916:
	subs	r3, r0, #0
	beq	.L16823
.LBB29640:
.LBI29640:
.LBB29641:
	ldr	r2, .L16851+16
	ldrb	r2, [r2, #4]	@ zero_extendqisi2
.LBE29641:
.LBE29640:
	tst	r2, #1
	bne	.L16849
.LVL16917:
.L16831:
	add	r5, r5, #12288
.LVL16918:
	ldr	r2, [r5, #584]	@ float
.LVL16919:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL16920:
	ldr	r0, [r4]	@ unaligned
.LVL16921:
.LBB29642:
.LBI29642:
.LBB29643:
	vstr.32	s18, [r3, #12]
.LVL16922:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL16923:
.LBE29643:
.LBE29642:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL16924:
	ldr	lr, [r4, #4]	@ unaligned
.LVL16925:
.LBB29644:
.LBI29644:
.LBB29645:
	vstr.32	s19, [r3, #36]
.LVL16926:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL16927:
.LBE29645:
.LBE29644:
	ldr	ip, [r6, #8]	@ float
.LVL16928:
	ldr	lr, [r7, #8]	@ float
.LVL16929:
	ldr	r1, [r4, #8]	@ unaligned
.LVL16930:
.LBB29646:
.LBI29646:
.LBB29647:
	vstr.32	s19, [r3, #60]
.LVL16931:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE29647:
.LBE29646:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL16932:
.LBB29649:
.LBB29648:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL16933:
.LBE29648:
.LBE29649:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L16850
	ldr	lr, [r6]	@ float
.LVL16934:
	ldr	r4, [r7]	@ float
.LVL16935:
.LBB29650:
.LBI29650:
.LBB29651:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL16936:
.LBE29651:
.LBE29650:
	ldr	r0, [r6, #8]	@ float
.LVL16937:
	ldr	lr, [r7, #8]	@ float
.LVL16938:
.LBB29652:
.LBI29652:
.LBB29653:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL16939:
.LBE29653:
.LBE29652:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL16940:
.LBB29654:
.LBI29654:
.LBB29655:
	vstr.32	s18, [r3, #132]
.LVL16941:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL16942:
.LBE29655:
.LBE29654:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL16943:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL16944:
.L16846:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L16824
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L16824
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL16945:
	cmp	r1, #0
	bne	.L16824
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL16946:
	b	.L16823
.LVL16947:
.L16848:
	vldr.32	s15, .L16851+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L16830
.LVL16948:
.L16850:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL16949:
.LBB29656:
.LBI29656:
.LBB29657:
	vstr.32	s18, [r3, #84]
.LVL16950:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL16951:
.LBE29657:
.LBE29656:
	b	.L16823
.LVL16952:
.L16849:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL16953:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL16954:
	ldr	r3, [sp, #12]
	b	.L16831
.LVL16955:
.L16847:
.LBB29658:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L16851+20
.LVL16956:
	strb	r2, [r3, #1947]
.LBE29658:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL16957:
.LBB29659:
	b	logWarn
.LVL16958:
.L16852:
	.align	2
.L16851:
	.word	0
	.word	981467136
	.word	1065353216
	.word	.LANCHOR17
	.word	.LANCHOR5
	.word	.LC448
.LBE29659:
.LFE489:
	.size	emitQuad, .-emitQuad
@@ n3ds helper
emitQuad:
.LVL17423:
.LFB489:
	@ args = 4, pretend = 0, frame = 8
	@ frame_needed = 0, uses_anonymous_args = 0
	push	{r4, r5, r6, r7, r8, lr}
	vpush.64	{d8, d9}
	mov	r6, r3
	add	r3, r0, #20480
.LVL17424:
	mov	r7, r2
	ldrb	r2, [r3, #1616]	@ zero_extendqisi2
.LVL17425:
	sub	sp, sp, #16
	cmp	r2, #17
	mov	r5, r0
	mov	r8, r1
	vmov.f32	s18, s0
	vmov.f32	s16, s1
	vmov.f32	s19, s2
	vmov.f32	s17, s3
	ldr	r4, [sp, #56]
	beq	.L17589
.LVL17426:
.L17567:
	ldrb	r2, [r4, #7]	@ zero_extendqisi2
	ldrb	r3, [r4, #3]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #11]	@ zero_extendqisi2
	orr	r3, r3, r2
	ldrb	r2, [r4, #15]	@ zero_extendqisi2
	orrs	r3, r3, r2
	bne	.L17569
	mov	r0, r5
.LVL17427:
	bl	transparentDrawIsNoop
.LVL17428:
	cmp	r0, #0
	bne	.L17566
.L17569:
	add	r3, r5, #15808
	add	r3, r3, #56
	cmp	r8, r3
	beq	.L17570
	mov	r0, r5
	bl	recordingSurface
.LVL17429:
	cmp	r0, #0
	beq	.L17572
.LBB29955:
	ldr	r3, .L17594+12
	ldrb	r2, [r3]	@ zero_extendqisi2
	cmp	r2, #0
	beq	.L17590
.LVL17430:
.L17566:
.LBE29955:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17431:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17432:
.L17570:
	mov	r1, r4
	mov	r0, r5
	bl	solidDrawIsNoop
.LVL17433:
	cmp	r0, #0
	bne	.L17566
	mov	r0, r5
	bl	recordingSurface
.LVL17434:
	subs	r1, r0, #0
	beq	.L17572
	vldr.32	s3, .L17594
.LVL17435:
	mov	r3, r7
	mov	r0, r5
.LVL17436:
	mov	r2, #-2147483648
	vmov.f32	s2, s3
.LVL17437:
	vmov.f32	s1, s3
.LVL17438:
	vmov.f32	s0, s3
.LVL17439:
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	recordQuad
.LVL17440:
	b	.L17566
.LVL17441:
.L17572:
	vldr.32	s15, .L17594+4
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movge	r3, #1
	movlt	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movlt	r3, #0
	andge	r3, r3, #1
	cmp	r3, #0
	bne	.L17591
.L17573:
	mov	r2, #1
	mov	r1, r8
	str	r2, [sp]
	mov	r0, r5
.LVL17442:
	mov	r2, #6
	bl	reserveBatch
.LVL17443:
	subs	r3, r0, #0
	beq	.L17566
.LBB29956:
.LBI29956:
.LBB29957:
	ldr	r2, .L17594+16
	ldrb	r2, [r2]	@ zero_extendqisi2
.LBE29957:
.LBE29956:
	tst	r2, #1
	bne	.L17592
.LVL17444:
.L17574:
	add	r5, r5, #12288
.LVL17445:
	ldr	r2, [r5, #584]	@ float
.LVL17446:
	ldr	ip, [r7]	@ float
	ldr	r1, [r6]	@ float
.LVL17447:
	ldr	r0, [r4]	@ unaligned
.LVL17448:
.LBB29958:
.LBI29958:
.LBB29959:
	vstr.32	s18, [r3, #12]
.LVL17449:
	vstr.32	s16, [r3, #16]
	str	r0, [r3, #20]
	str	ip, [r3]	@ float
	str	r1, [r3, #4]	@ float
	str	r2, [r3, #8]	@ float
.LVL17450:
.LBE29959:
.LBE29958:
	ldr	ip, [r7, #4]	@ float
	ldr	r1, [r6, #4]	@ float
.LVL17451:
	ldr	lr, [r4, #4]	@ unaligned
.LVL17452:
.LBB29960:
.LBI29960:
.LBB29961:
	vstr.32	s19, [r3, #36]
.LVL17453:
	vstr.32	s16, [r3, #40]
	str	lr, [r3, #44]
	str	r2, [r3, #32]	@ float
	str	ip, [r3, #24]	@ float
	str	r1, [r3, #28]	@ float
.LVL17454:
.LBE29961:
.LBE29960:
	ldr	ip, [r6, #8]	@ float
.LVL17455:
	ldr	lr, [r7, #8]	@ float
.LVL17456:
	ldr	r1, [r4, #8]	@ unaligned
.LVL17457:
.LBB29962:
.LBI29962:
.LBB29963:
	vstr.32	s19, [r3, #60]
.LVL17458:
	vstr.32	s17, [r3, #64]
	str	r1, [r3, #68]
.LBE29963:
.LBE29962:
	ldrb	r5, [r5, #3629]	@ zero_extendqisi2
.LVL17459:
.LBB29965:
.LBB29964:
	str	r2, [r3, #56]	@ float
	str	lr, [r3, #48]	@ float
	str	ip, [r3, #52]	@ float
.LVL17460:
.LBE29964:
.LBE29965:
	cmp	r5, #0
	ldr	ip, [r4, #12]	@ unaligned
	bne	.L17593
	ldr	lr, [r6]	@ float
.LVL17461:
	ldr	r4, [r7]	@ float
.LVL17462:
.LBB29966:
.LBI29966:
.LBB29967:
	vstr.32	s18, [r3, #84]
	vstr.32	s16, [r3, #88]
	str	r0, [r3, #92]
	str	r2, [r3, #80]	@ float
	str	r4, [r3, #72]	@ float
	str	lr, [r3, #76]	@ float
.LVL17463:
.LBE29967:
.LBE29966:
	ldr	r0, [r6, #8]	@ float
.LVL17464:
	ldr	lr, [r7, #8]	@ float
.LVL17465:
.LBB29968:
.LBI29968:
.LBB29969:
	vstr.32	s19, [r3, #108]
	vstr.32	s17, [r3, #112]
	str	r1, [r3, #116]
	str	r2, [r3, #104]	@ float
	str	lr, [r3, #96]	@ float
	str	r0, [r3, #100]	@ float
.LVL17466:
.LBE29969:
.LBE29968:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL17467:
.LBB29970:
.LBI29970:
.LBB29971:
	vstr.32	s18, [r3, #132]
.LVL17468:
	vstr.32	s17, [r3, #136]
	str	r2, [r3, #128]	@ float
	str	ip, [r3, #140]
	str	r0, [r3, #120]	@ float
	str	r1, [r3, #124]	@ float
.LVL17469:
.LBE29971:
.LBE29970:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
.LVL17470:
	pop	{r4, r5, r6, r7, r8, pc}
.LVL17471:
.L17589:
	ldrb	r2, [r3, #1624]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17567
	ldrb	r2, [r3, #1625]	@ zero_extendqisi2
	cmp	r2, #0
	bne	.L17567
	ldrb	r1, [r3, #1636]	@ zero_extendqisi2
.LVL17472:
	cmp	r1, #0
	bne	.L17567
	mov	r3, r7
	mov	r2, r8
	str	r4, [sp, #4]
	str	r6, [sp]
	bl	castleQuad
.LVL17473:
	b	.L17566
.LVL17474:
.L17591:
	vldr.32	s15, .L17594+8
	vcmpe.f32	s16, s15
	vmrs	APSR_nzcv, FPSCR
	vcmpe.f32	s17, s15
	movls	r3, #1
	movhi	r3, #0
	vmrs	APSR_nzcv, FPSCR
	movhi	r3, #0
	andls	r3, r3, #1
	b	.L17573
.LVL17475:
.L17593:
	ldr	r0, [r7, #12]	@ float
	ldr	r1, [r6, #12]	@ float
.LVL17476:
.LBB29972:
.LBI29972:
.LBB29973:
	vstr.32	s18, [r3, #84]
.LVL17477:
	vstr.32	s17, [r3, #88]
	str	r2, [r3, #80]	@ float
	str	ip, [r3, #92]
	str	r0, [r3, #72]	@ float
	str	r1, [r3, #76]	@ float
.LVL17478:
.LBE29973:
.LBE29972:
	b	.L17566
.LVL17479:
.L17592:
	mov	r2, r6
	mov	r1, r7
	mov	r0, r5
.LVL17480:
	str	r3, [sp, #12]
	bl	shopBoundsQuad
.LVL17481:
	ldr	r3, [sp, #12]
	b	.L17574
.LVL17482:
.L17590:
.LBB29974:
	mov	r2, #1
	mov	r1, #1024
	ldr	r0, .L17594+20
.LVL17483:
	strb	r2, [r3]
.LBE29974:
	add	sp, sp, #16
	@ sp needed
	vldm	sp!, {d8-d9}
	pop	{r4, r5, r6, r7, r8, lr}
.LVL17484:
.LBB29975:
	b	logWarn
.LVL17485:
.L17595:
	.align	2
.L17594:
	.word	0
	.word	981467136
	.word	1065353216
	.word	logged_.93
	.word	shopTrace
	.word	.LC448
.LBE29975:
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
