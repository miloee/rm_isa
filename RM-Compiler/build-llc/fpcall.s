	.file	"llc-fpcall.ll"
	.text
	.globl	g                               # -- Begin function g
	.type	g,@function
g:                                      # @g
# %bb.0:                                # %entry
	fadd.d r21, r21, r22
	jalr r0, r16, 0
.Lfunc_end0:
	.size	g, .Lfunc_end0-g
                                        # -- End function
	.globl	f                               # -- Begin function f
	.type	f,@function
f:                                      # @f
# %bb.0:                                # %entry
	addi r18, r18, -8
	sd r16, 0(r18)
	jal r16, g
	mv r21, r21
	ld r16, 0(r18)
	addi r18, r18, 8
	jalr r0, r16, 0
.Lfunc_end1:
	.size	f, .Lfunc_end1-f
                                        # -- End function
	.section	".note.GNU-stack","",@progbits
