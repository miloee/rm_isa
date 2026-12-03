	.file	"loop.ll"
	.text
	.globl	sum                             # -- Begin function sum
	.type	sum,@function
sum:                                    # @sum
# %bb.0:                                # %entry
	addi r18, r18, -32
	movz r0, 0, 0
	sd r21, 8(r18)
	mv r1, r0
	sd r1, 16(r18)
	sd r0, 24(r18)
	b .LBB0_1
.LBB0_1:                                # %loop
                                        # =>This Inner Loop Header: Depth=1
	ld r1, 8(r18)
	ld r2, 24(r18)
	ld r0, 16(r18)
	movz r3, 1, 0
	add r3, r0, r3
	add r2, r2, r3
	sd r2, 0(r18)
	sd r3, 16(r18)
	sd r2, 24(r18)
	blt r0, r1, .LBB0_1
	b .LBB0_2
.LBB0_2:                                # %exit
	ld r21, 0(r18)
	ret
.Lfunc_end0:
	.size	sum, .Lfunc_end0-sum
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
