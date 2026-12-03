	.file	"loop.ll"
	.text
	.globl	sum                             # -- Begin function sum
	.type	sum,@function
sum:                                    # @sum
# %bb.0:                                # %entry
	addi r18, r18, -40
	lu12i r0, 0
	sd r21, 16(r18)
	mv r1, r0
	sd r1, 24(r18)
	sd r0, 32(r18)
	jal r0, .LBB0_1
.LBB0_1:                                # %loop
                                        # =>This Inner Loop Header: Depth=1
	ld r1, 16(r18)
	ld r0, 24(r18)
	ld r2, 32(r18)
	sd r2, 0(r18)
	sd r0, 8(r18)
	bge r0, r1, .LBB0_3
	jal r0, .LBB0_2
.LBB0_2:                                # %body
                                        #   in Loop: Header=BB0_1 Depth=1
	ld r0, 0(r18)
	ld r1, 8(r18)
	lu12i r2, 0
	addi r2, r2, 1
	add r1, r1, r2
	add r0, r0, r1
	sd r1, 24(r18)
	sd r0, 32(r18)
	jal r0, .LBB0_1
.LBB0_3:                                # %exit
	ld r21, 0(r18)
	addi r18, r18, 40
	jalr r0, r16, 0
.Lfunc_end0:
	.size	sum, .Lfunc_end0-sum
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
