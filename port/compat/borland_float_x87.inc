/* borland_float_x87.inc - x87 math routines for borland_float.c (included once, top-level asm).
 * Each routine is the instruction sequence of the corresponding BC5 RTL routine (SIN/COS/TAN.ASM with F87SINE.ASM,
 * ATAN/ATAN2.ASM with F87ATAN.ASM, ACOSASIN.ASM, SQRT, FMOD, FLOOR/CEIL with ROUND.ASM, EXP with F87EXP, LOG with
 * F87LOG, POW), written again for GNU/LLVM intel syntax.  The no-operand TASM forms are spelled out:
 * fadd = faddp st(1),st; fmul = fmulp st(1),st; fsub = fsubp st(1),st (DE E9: st1 = st1 - st0);
 * fdiv = fdivp st(1),st (DE F9: st1 = st1 / st0); fdivr / FDIVRP ST(1),ST = DE F1 (st1 = st0 / st1);
 * FSUBRP ST(1),ST = DE E1 (st1 = st0 - st1).  Those four are written as .byte to rule out any assembler's
 * operand-order convention.  Results stay in ST(0) at 80 bits, as in Borland.
 * Error calls: _port_matherr(why, name, double *arg1, double *arg2, double retval), cdecl, like Borland's __matherr. */
#define BF_FSUBP  ".byte 0xDE,0xE9\n"
#define BF_FSUBRP ".byte 0xDE,0xE1\n"
#define BF_FDIVP  ".byte 0xDE,0xF9\n"
#define BF_FDIVRP ".byte 0xDE,0xF1\n"
#define BF_FMULP  ".byte 0xDE,0xC9\n"
#define BF_FADDP  ".byte 0xDE,0xC1\n"
/* matherr call with a fixed return value constant RV (a label) */
#define BF_MERR(WHY, NAME, ARG1, ARG2, RV) \
   "push dword ptr [" RV "+4]\n push dword ptr [" RV "]\n" ARG2 ARG1 \
   "mov eax, offset " NAME "\n push eax\n push " WHY "\n call _port_matherr\n add esp, 24\n"
#define BF_NOARG "push 0\n"

__asm__(
".intel_syntax noprefix\n"
".section .rdata,\"dr\"\n"
".balign 4\n"
"bf_piBy4:   .byte 0x35,0xC2,0x68,0x21,0xA2,0xDA,0x0F,0xC9,0xFE,0x3F\n"
".balign 4\n"
"bf_piBy2:   .byte 0x35,0xC2,0x68,0x21,0xA2,0xDA,0x0F,0xC9,0xFF,0x3F\n"
".balign 4\n"
"bf_sqrt2:   .byte 0x85,0x64,0xDE,0xF9,0x33,0xF3,0x04,0xB5,0xFF,0x3F\n"
".balign 4\n"
"bf_NANtrig_f: .long 0xFFC04200\n"
"bf_NANlog_f:  .long 0xFFC04800\n"
"bf_infinity_f: .long 0x7F800000\n"
"bf_half_f:    .long 0x3F000000\n"
"bf_NANTRIG:   .short 0x0000,0x0000,0x0420,0x7FF8\n"
"bf_NANINVTRIG: .short 0x0000,0x0000,0x0440,0x7FF8\n"
"bf_NANSQRT:   .short 0x0000,0x0000,0x0020,0x7FF8\n"
"bf_NANLOG:    .short 0x0000,0x0000,0x0480,0xFFF8\n"
"bf_huge_dble: .short 0x0000,0x0000,0x0000,0x7FF0\n"
"bf_zero:      .short 0,0,0,0\n"
"bf_one:       .short 0,0,0,0x3FF0\n"
"bf_s_sin: .asciz \"sin\"\n"
"bf_s_cos: .asciz \"cos\"\n"
"bf_s_tan: .asciz \"tan\"\n"
"bf_s_atan2: .asciz \"atan2\"\n"
"bf_s_acos: .asciz \"acos\"\n"
"bf_s_asin: .asciz \"asin\"\n"
"bf_s_sqrt: .asciz \"sqrt\"\n"
"bf_s_log: .asciz \"log\"\n"
"bf_s_exp: .asciz \"exp\"\n"
"bf_s_pow: .asciz \"pow\"\n"
".text\n"

/* ---- F87SINE: sine, cosine, tangent of ST(0) ---- */
".balign 16\n"
"bf_f87_Sine: mov cl, 0\n jmp bf_trig\n"
"bf_f87_Cosine: mov cl, 2\n jmp bf_trig\n"
"bf_f87_Tangent: mov cl, 4\n"
"bf_trig:\n"
" fxam\n sub esp, 4\n fstsw word ptr [esp]\n fwait\n mov ah, byte ptr [esp+1]\n sahf\n"
" jc .Ltrig_badParam\n jnz .Ltrig_normal\n"
" cmp cl, 2\n jne .Ltrig_noChange\n fstp st(0)\n fld1\n"
".Ltrig_noChange:\n jmp .Ltrig_end\n"
".Ltrig_badParam:\n jz .Ltrig_end\n jnp .Ltrig_end\n fstp st(0)\n fld dword ptr [bf_NANtrig_f]\n ftst\n jmp .Ltrig_end\n"
".Ltrig_tooBig:\n fcompp\n fld dword ptr [bf_NANtrig_f]\n ftst\n jmp .Ltrig_end\n"
".Ltrig_normal:\n fabs\n fld tbyte ptr [bf_piBy4]\n fxam\n fxch st(1)\n fprem\n"
" mov ch, 2\n and ch, ah\n shr ch, 1\n"
" fstsw word ptr [esp]\n fwait\n mov ah, byte ptr [esp+1]\n sahf\n jp .Ltrig_tooBig\n"
" mov al, 3\n and al, ah\n shl ah, 1\n shl ah, 1\n rcl al, 1\n add al, 0xFC\n rcl al, 1\n"
" cmp cl, 2\n jne .Ltrig_notCosine\n add al, cl\n mov ch, 0\n"
".Ltrig_notCosine:\n and al, 7\n test al, 1\n jz .Ltrig_evens\n" BF_FSUBP " jmp .Ltrig_ptan\n"
".Ltrig_evens:\n fstp st(1)\n"
".Ltrig_ptan:\n fptan\n cmp cl, 4\n je .Ltrig_tangent\n test al, 3\n jpe .Ltrig_sineOctant\n fxch st(1)\n"
".Ltrig_sineOctant:\n fld st(1)\n fmul st(0), st(0)\n fxch st(1)\n fmul st(0), st(0)\n" BF_FADDP " fsqrt\n"
" shr al, 1\n shr al, 1\n xor al, ch\n jz .Ltrig_sineDiv\n fchs\n"
".Ltrig_sineDiv:\n" BF_FDIVP " jmp .Ltrig_end\n"
".Ltrig_tangent:\n mov ah, al\n shr ah, 1\n and ah, 1\n xor ah, ch\n jz .Ltrig_tanSigned\n fchs\n"
".Ltrig_tanSigned:\n test al, 3\n jpe .Ltrig_ratio\n fxch st(1)\n ftst\n fstsw word ptr [esp]\n fwait\n"
" test byte ptr [esp+1], 0x40\n jz .Ltrig_ratio\n fcompp\n fld dword ptr [bf_infinity_f]\n jmp .Ltrig_end\n"
".Ltrig_ratio:\n" BF_FDIVP
".Ltrig_end:\n add esp, 4\n ret\n"

/* ---- sin, cos, tan ---- */
#define BF_TRIGFN(NAME, HELPER) \
".balign 16\n.globl _port_" NAME "\n_port_" NAME ":\n push ebp\n mov ebp, esp\n push ebx\n fld qword ptr [ebp+8]\n" \
" mov ax, 0x7FF0\n and ax, word ptr [ebp+14]\n cmp ax, 0x4340\n jae .L" NAME "_tooLarge\n call " HELPER "\n" \
".L" NAME "_end:\n pop ebx\n pop ebp\n ret\n" \
".L" NAME "_tooLarge:\n fstp st(0)\n" BF_MERR("5", "bf_s_" NAME, "lea eax, [ebp+8]\n push eax\n", BF_NOARG, "bf_NANTRIG") " jmp .L" NAME "_end\n"
BF_TRIGFN("sin", "bf_f87_Sine")
BF_TRIGFN("cos", "bf_f87_Cosine")
BF_TRIGFN("tan", "bf_f87_Tangent")

/* ---- F87ATAN ---- */
".balign 16\n"
"bf_f87_ArcTan:\n fxam\n sub esp, 4\n fstsw word ptr [esp]\n fwait\n mov ah, byte ptr [esp+1]\n sahf\n xchg cx, ax\n"
" jc .Latan_badParam\n jnz .Latan_normal\n jmp .Latan_end\n"
".Latan_badParam:\n jz .Latan_end\n jnp .Latan_end\n fstp st(0)\n fld tbyte ptr [bf_piBy2]\n jmp .Latan_setSign\n"
".Latan_of1:\n fcompp\n fld tbyte ptr [bf_piBy4]\n jmp .Latan_setSign\n"
".Latan_normal:\n fabs\n fld1\n fcom st(1)\n fstsw word ptr [esp]\n fwait\n mov ah, byte ptr [esp+1]\n sahf\n"
" je .Latan_of1\n jnc .Latan_ordered\n fxch st(1)\n"
".Latan_ordered:\n fpatan\n jnc .Latan_setSign\n fld tbyte ptr [bf_piBy2]\n" BF_FSUBP " xor ch, 2\n"
".Latan_setSign:\n test ch, 2\n jz .Latan_end\n fchs\n"
".Latan_end:\n add esp, 4\n ret\n"

".balign 16\n.globl _port_atan\n_port_atan:\n push ebp\n mov ebp, esp\n push ebx\n fld qword ptr [ebp+8]\n call bf_f87_ArcTan\n pop ebx\n pop ebp\n ret\n"

/* ---- atan2(y, x): y at [ebp+8], x at [ebp+16] ---- */
".balign 16\n.globl _port_atan2\n_port_atan2:\n push ebp\n mov ebp, esp\n push ebx\n"
" fld qword ptr [ebp+16]\n mov ax, word ptr [ebp+22]\n and al, 0xF0\n mov bx, word ptr [ebp+14]\n and bl, 0xF0\n shl bx, 1\n"
" fld qword ptr [ebp+8]\n jz .Lat2_yIsZero\n shl ax, 1\n jz .Lat2_xIsZero\n cmp ax, 0xFFE0\n jae .Lat2_xIsInf\n"
" cmp bx, 0xFFE0\n jae .Lat2_xIsZero\n" BF_FDIVRP " call bf_f87_ArcTan\n"
".Lat2_setQuad:\n test byte ptr [ebp+23], 0x80\n jz .Lat2_end\n fldpi\n test byte ptr [ebp+15], 0x80\n jz .Lat2_2ndQuad\n"
BF_FSUBP " jmp .Lat2_end\n"
".Lat2_2ndQuad:\n" BF_FADDP " jmp .Lat2_end\n"
".Lat2_yIsZero:\n rcl cx, 1\n shl ax, 1\n jz .Lat2_indeterminate\n jc .Lat2_retPi\n fstp st(1)\n jmp .Lat2_end\n"
".Lat2_retPi:\n fstp st(0)\n fstp st(0)\n fldpi\n shr cx, 1\n jnc .Lat2_end\n fchs\n jmp .Lat2_end\n"
".Lat2_xIsZero:\n fstp st(0)\n fstp st(0)\n fld tbyte ptr [bf_piBy2]\n test byte ptr [ebp+15], 0x80\n jz .Lat2_end\n fchs\n jmp .Lat2_end\n"
".Lat2_xIsInf:\n cmp bx, 0xFFE0\n jae .Lat2_indeterminate\n fstp st(0)\n fstp st(0)\n fldz\n jmp .Lat2_setQuad\n"
".Lat2_indeterminate:\n fstp st(0)\n fstp st(0)\n"
BF_MERR("1", "bf_s_atan2", "lea eax, [ebp+16]\n push eax\n", "lea eax, [ebp+8]\n push eax\n", "bf_NANINVTRIG")
".Lat2_end:\n pop ebx\n pop ebp\n ret\n"

/* ---- AcosAsin(whoS [ebp+8], flags [ebp+12], xP [ebp+16]); status [ebp-4], temp [ebp-8] ---- */
".balign 16\n"
"bf_AcosAsin:\n push ebp\n mov ebp, esp\n sub esp, 8\n push esi\n"
" mov dx, word ptr [ebp+12]\n mov esi, dword ptr [ebp+16]\n mov cx, word ptr [esi+6]\n and byte ptr [esi+7], 0x7F\n"
" fld qword ptr [esi]\n shl cx, 1\n rcr dh, 1\n jcxz .Lacs_zero\n cmp cx, 0x7FE0\n jae .Lacs_extreme\n"
" fld1\n fld st(1)\n fmul st(0), st(0)\n" BF_FSUBP " fsqrt\n fcom st(1)\n fstsw word ptr [ebp-4]\n mov ah, 0x41\n fwait\n"
" and ah, byte ptr [ebp-3]\n jz .Lacs_atan\n add ah, ah\n js .Lacs_pi_4\n fxch st(1)\n not dl\n"
".Lacs_atan:\n fpatan\n or dl, dl\n jz .Lacs_sign\n mov word ptr [ebp-8], -1\n fild word ptr [ebp-8]\n fldpi\n fscale\n fstp st(1)\n" BF_FSUBRP
".Lacs_sign:\n or dh, dh\n jns .Lacs_end\n fchs\n cmp byte ptr [ebp+12], 0xFF\n jne .Lacs_end\n fldpi\n" BF_FADDP " jmp .Lacs_end\n"
".Lacs_zero:\n mov dh, 0\n fstp st(0)\n cmp byte ptr [ebp+12], 0xFF\n je .Lacs_resultP2\n"
".Lacs_resultZ:\n fldz\n jmp .Lacs_sign\n"
".Lacs_extreme:\n ja .Lacs_domain\n mov ax, word ptr [esi+4]\n or ax, word ptr [esi+2]\n or ax, word ptr [esi]\n jnz .Lacs_domain\n"
" fstp st(0)\n cmp byte ptr [ebp+12], 0xFF\n je .Lacs_resultZ\n"
".Lacs_resultP2:\n mov word ptr [ebp-8], -1\n fild word ptr [ebp-8]\n fldpi\n fscale\n fstp st(1)\n jmp .Lacs_sign\n"
".Lacs_pi_4:\n fstp st(0)\n fstp st(0)\n mov word ptr [ebp-8], -2\n fild word ptr [ebp-8]\n fldpi\n fscale\n fstp st(1)\n jmp .Lacs_sign\n"
".Lacs_domain:\n or byte ptr [esi+7], dh\n fstp st(0)\n"
" push dword ptr [bf_NANINVTRIG+4]\n push dword ptr [bf_NANINVTRIG]\n push 0\n push dword ptr [ebp+16]\n push dword ptr [ebp+8]\n push 1\n"
" call _port_matherr\n add esp, 24\n"
".Lacs_end:\n pop esi\n mov esp, ebp\n pop ebp\n ret\n"
".balign 16\n.globl _port_acos\n_port_acos:\n push ebp\n mov ebp, esp\n lea eax, [ebp+8]\n push eax\n push 0xFF\n mov eax, offset bf_s_acos\n push eax\n call bf_AcosAsin\n mov esp, ebp\n pop ebp\n ret\n"
".balign 16\n.globl _port_asin\n_port_asin:\n push ebp\n mov ebp, esp\n lea eax, [ebp+8]\n push eax\n push 0\n mov eax, offset bf_s_asin\n push eax\n call bf_AcosAsin\n mov esp, ebp\n pop ebp\n ret\n"

/* ---- sqrt ---- */
".balign 16\n.globl _port_sqrt\n_port_sqrt:\n push ebp\n mov ebp, esp\n fld qword ptr [ebp+8]\n mov ax, word ptr [ebp+14]\n shl ax, 1\n"
" jz .Lsqrt_end\n jc .Lsqrt_imag\n fsqrt\n"
".Lsqrt_end:\n pop ebp\n ret\n"
".Lsqrt_imag:\n fstp st(0)\n" BF_MERR("1", "bf_s_sqrt", "lea eax, [ebp+8]\n push eax\n", BF_NOARG, "bf_NANSQRT") " jmp .Lsqrt_end\n"

/* ---- fmod(x [ebp+8], y [ebp+16]); status [ebp-4] ---- */
".balign 16\n.globl _port_fmod\n_port_fmod:\n push ebp\n mov ebp, esp\n sub esp, 4\n"
" fld qword ptr [ebp+16]\n mov ax, word ptr [ebp+22]\n shl ax, 1\n jz .Lmod_resultZero\n cmp ax, 0xFFE0\n jae .Lmod_isX\n"
" fld qword ptr [ebp+8]\n mov ax, word ptr [ebp+14]\n shl ax, 1\n jz .Lmod_xZero\n cmp ax, 0xFFE0\n jae .Lmod_xZero\n"
".Lmod_keepTrying:\n fprem\n fstsw word ptr [ebp-4]\n fwait\n mov ax, word ptr [ebp-4]\n sahf\n jp .Lmod_keepTrying\n fstp st(1)\n"
".Lmod_end:\n mov esp, ebp\n pop ebp\n ret\n"
".Lmod_isX:\n fstp st(0)\n fld qword ptr [ebp+8]\n jmp .Lmod_end\n"
".Lmod_xZero:\n fstp st(0)\n"
".Lmod_resultZero:\n fstp st(0)\n fldz\n jmp .Lmod_end\n"

/* ---- _round (ch = rounding bits for the high byte of the control word), floor, ceil ---- */
".balign 16\n"
"bf_round:\n push ebp\n mov ebp, esp\n sub esp, 4\n fstcw word ptr [ebp-4]\n mov ax, 0xF3FF\n fwait\n mov dx, word ptr [ebp-4]\n"
" and ax, dx\n or ah, ch\n mov word ptr [ebp-4], ax\n fldcw word ptr [ebp-4]\n frndint\n mov word ptr [ebp-4], dx\n fldcw word ptr [ebp-4]\n"
" mov esp, ebp\n pop ebp\n ret\n"
".balign 16\n.globl _port_floor\n_port_floor:\n push ebp\n mov ebp, esp\n fld qword ptr [ebp+8]\n mov ax, word ptr [ebp+14]\n shl ax, 1\n"
" cmp ax, 0x8680\n ja .Lfloor_end\n mov ch, 4\n call bf_round\n.Lfloor_end:\n pop ebp\n ret\n"
".balign 16\n.globl _port_ceil\n_port_ceil:\n push ebp\n mov ebp, esp\n fld qword ptr [ebp+8]\n mov ax, word ptr [ebp+14]\n shl ax, 1\n"
" cmp ax, 0x8680\n ja .Lceil_end\n mov ch, 8\n call bf_round\n.Lceil_end:\n pop ebp\n ret\n"

/* ---- F87EXP: e^ST(0) (cl = 1); term1 [esp], status [esp+2] ---- */
".balign 16\n"
"bf_f87_Exp:\n fldl2e\n mov cl, 1\n fxch st(1)\n"
" fxam\n sub esp, 4\n fstsw word ptr [esp+2]\n jcxz .Lx_deppaws\n fxch st(1)\n"
".Lx_deppaws:\n fwait\n mov ah, byte ptr [esp+3]\n sahf\n xchg bx, ax\n jc .Lx_badParam\n jnz .Lx_normal\n"
" fstp st(0)\n jcxz .Lx_result1\n fstp st(0)\n"
".Lx_result1:\n fld1\n jmp .Lx_end\n"
".Lx_badParam:\n jcxz .Lx_badNowTos\n fstp st(0)\n"
".Lx_badNowTos:\n jz .Lx_empty\n jnp .Lx_empty\n fstp st(0)\n fld dword ptr [bf_infinity_f]\n jmp .Lx_setSign\n"
".Lx_empty:\n ftst\n jmp .Lx_end\n"
".Lx_normal:\n jcxz .Lx_scaled\n" BF_FMULP
".Lx_scaled:\n fabs\n fcom dword ptr [bf_half_f]\n fstsw word ptr [esp+2]\n fwait\n test byte ptr [esp+3], 0x41\n jz .Lx_notSimple\n"
" f2xm1\n fld1\n" BF_FADDP " jmp .Lx_setSign\n"
".Lx_notSimple:\n fld1\n fld st(1)\n fstcw word ptr [esp+2]\n fscale\n or byte ptr [esp+3], 0x0F\n fldcw word ptr [esp+2]\n frndint\n"
" and byte ptr [esp+3], 0xF3\n fldcw word ptr [esp+2]\n fist word ptr [esp]\n fxch st(1)\n fchs\n fxch st(1)\n fscale\n fstp st(1)\n" BF_FSUBP
" f2xm1\n fld1\n" BF_FADDP " shr word ptr [esp], 1\n jnc .Lx_noHalf\n fld tbyte ptr [bf_sqrt2]\n" BF_FMULP
".Lx_noHalf:\n fild word ptr [esp]\n fxch st(1)\n fscale\n fstp st(1)\n"
".Lx_setSign:\n test bh, 2\n jz .Lx_end\n fld1\n" BF_FDIVRP
".Lx_end:\n add esp, 4\n ret\n"

/* ---- exp ---- */
".balign 16\n.globl _port_exp\n_port_exp:\n push ebp\n mov ebp, esp\n push ebx\n fld qword ptr [ebp+8]\n"
" mov ax, 0x7FFF\n and ax, word ptr [ebp+14]\n cmp ax, 0x4086\n jae .Lexp_tooBig\n"
".Lexp_justFits:\n call bf_f87_Exp\n"
".Lexp_end:\n pop ebx\n pop ebp\n ret\n"
".Lexp_tooBig:\n mov ax, 0xFFFF\n ja .Lexp_excess\n mov ax, word ptr [ebp+12]\n"
".Lexp_excess:\n test byte ptr [ebp+15], 0x80\n jnz .Lexp_tooTiny\n cmp ax, 0x2E42\n jb .Lexp_justFits\n"
" mov edx, 3\n mov ecx, offset bf_huge_dble\n jmp .Lexp_err\n"
".Lexp_tooTiny:\n cmp ax, 0x232B\n jb .Lexp_justFits\n mov edx, 4\n mov ecx, offset bf_zero\n"
".Lexp_err:\n fstp st(0)\n push dword ptr [ecx+4]\n push dword ptr [ecx]\n push 0\n lea eax, [ebp+8]\n push eax\n"
" mov eax, offset bf_s_exp\n push eax\n push edx\n call _port_matherr\n add esp, 24\n jmp .Lexp_end\n"

/* ---- F87LOG: ln ST(0); temp [esp], status [esp+10] ---- */
".balign 16\n"
"bf_f87_Log:\n fldln2\n fxch st(1)\n sub esp, 12\n fxam\n fstsw word ptr [esp+10]\n fwait\n mov ah, byte ptr [esp+11]\n sahf\n"
" jc .Llg_bad\n jz .Llg_tiny\n test ah, 2\n jz .Llg_normal\n"
".Llg_tiny:\n fstp st(0)\n jmp .Llg_indef\n"
".Llg_bad:\n jz .Llg_empty\n fstp st(1)\n jnp .Llg_empty\n fstp st(1)\n test ah, 2\n jz .Llg_end\n"
".Llg_indef:\n fstp st(0)\n fld dword ptr [bf_NANlog_f]\n"
".Llg_empty:\n ftst\n jmp .Llg_end\n"
".Llg_normal:\n fyl2x\n"
".Llg_end:\n add esp, 12\n ret\n"

/* ---- log; temp [ebp-8] ---- */
".balign 16\n.globl _port_log\n_port_log:\n push ebp\n mov ebp, esp\n sub esp, 8\n push ebx\n fld qword ptr [ebp+8]\n"
" mov ax, word ptr [ebp+14]\n shl ax, 1\n jz .Llog_zero\n jc .Llog_imag\n cmp ax, 0xFFE0\n je .Llog_inf\n call bf_f87_Log\n"
".Llog_end:\n pop ebx\n mov esp, ebp\n pop ebp\n ret\n"
".Llog_zero:\n mov edx, 2\n fld qword ptr [bf_huge_dble]\n fchs\n fstp qword ptr [ebp-8]\n lea ecx, [ebp-8]\n jmp .Llog_complain\n"
".Llog_inf:\n mov edx, 3\n mov ecx, offset bf_huge_dble\n jmp .Llog_complain\n"
".Llog_imag:\n mov edx, 1\n mov ecx, offset bf_NANLOG\n"
".Llog_complain:\n fstp st(0)\n push dword ptr [ecx+4]\n push dword ptr [ecx]\n push 0\n lea eax, [ebp+8]\n push eax\n"
" mov eax, offset bf_s_log\n push eax\n push edx\n call _port_matherr\n add esp, 24\n jmp .Llog_end\n"

/* ---- pow(x [ebp+8], y [ebp+16]); temp [ebp-8], templ [ebp-20], sword [ebp-24], negate [ebp-28] ---- */
".balign 16\n.globl _port_pow\n_port_pow:\n push ebp\n mov ebp, esp\n sub esp, 28\n push ebx\n mov byte ptr [ebp-28], 0\n"
" fld qword ptr [ebp+8]\n mov bx, 0x7FF0\n mov ax, word ptr [ebp+14]\n and ax, bx\n jz .Lpw_ofZero\n cmp ax, bx\n je .Lpw_ofInf\n"
" fld qword ptr [ebp+16]\n mov ax, word ptr [ebp+22]\n and ax, bx\n jz .Lpw_toZero\n cmp ax, bx\n je .Lpw_toInf\n jmp .Lpw_normal\n"
".Lpw_toInf:\n fstp qword ptr [ebp-8]\n fstp st(0)\n jmp .Lpw_overflow\n"
".Lpw_ofInf:\n fstp qword ptr [ebp-8]\n mov ax, word ptr [ebp+22]\n or ax, ax\n jge .Lpw_overflow\n"
" mov edx, 4\n mov ecx, offset bf_zero\n jmp .Lpw_complain\n"
".Lpw_toZero:\n fstp st(0)\n fstp st(0)\n fld1\n jmp .Lpw_end\n"
".Lpw_overflow:\n mov edx, 3\n lea ecx, [ebp-8]\n jmp .Lpw_complain\n"
".Lpw_ofZero:\n fstp st(0)\n mov ax, word ptr [ebp+22]\n or ax, ax\n jg .Lpw_zero\n mov edx, 1\n je .Lpw_zz\n"
" mov ecx, offset bf_huge_dble\n jmp .Lpw_complain\n"
".Lpw_zz:\n mov ecx, offset bf_one\n"
".Lpw_complain:\n push dword ptr [ecx+4]\n push dword ptr [ecx]\n lea eax, [ebp+16]\n push eax\n lea eax, [ebp+8]\n push eax\n"
" mov eax, offset bf_s_pow\n push eax\n push edx\n call _port_matherr\n add esp, 24\n jmp .Lpw_end\n"
".Lpw_zero:\n fldz\n jmp .Lpw_end\n"
".Lpw_normal:\n fclex\n frndint\n fstsw word ptr [ebp-24]\n fwait\n test byte ptr [ebp-24], 0x20\n jz .Lpw_integral\n fstp st(0)\n"
".Lpw_fractional:\n ftst\n fstsw word ptr [ebp-24]\n fwait\n mov ax, word ptr [ebp-24]\n sahf\n jae .Lpw_log\n fstp st(0)\n"
" mov edx, 1\n mov ecx, offset bf_NANLOG\n jmp .Lpw_complain\n"
".Lpw_log:\n call bf_f87_Log\n fmul qword ptr [ebp+16]\n fstp tbyte ptr [ebp-20]\n mov ax, 0x7FFF\n and ax, word ptr [ebp-12]\n"
" cmp ax, 0x4008\n jb .Lpw_justFits\n mov ax, 0xFFFF\n ja .Lpw_excess\n mov ax, word ptr [ebp-14]\n"
".Lpw_excess:\n test byte ptr [ebp-11], 0x80\n jnz .Lpw_tooTiny\n cmp ax, 0xB172\n jb .Lpw_justFits\n"
" mov edx, 3\n mov ecx, offset bf_huge_dble\n jmp .Lpw_complain\n"
".Lpw_tooTiny:\n cmp ax, 0xB172\n jb .Lpw_justFits\n mov edx, 4\n mov ecx, offset bf_zero\n jmp .Lpw_complain\n"
".Lpw_justFits:\n fld tbyte ptr [ebp-20]\n call bf_f87_Exp\n cmp byte ptr [ebp-28], 0\n je .Lpw_end\n fchs\n jmp .Lpw_end\n"
".Lpw_integral:\n mov cl, 4\n ror ax, cl\n sub ax, 0x3FF\n cmp ax, 63\n jb .Lpw_trueIntegral\n fstp st(0)\n jmp .Lpw_fractional\n"
".Lpw_trueIntegral:\n cmp al, 12\n jb .Lpw_shiftAndAdd\n"
".Lpw_unsafe:\n fistp qword ptr [ebp-8]\n test byte ptr [ebp+15], 0x80\n jz .Lpw_fractional\n fchs\n"
" test byte ptr [ebp-8], 1\n jz .Lpw_fractional\n mov byte ptr [ebp-28], 1\n jmp .Lpw_fractional\n"
".Lpw_shiftAndAdd:\n mov bx, word ptr [ebp+14]\n shl bx, 1\n sub bx, 0x7FE0\n mov dx, bx\n xchg cx, ax\n inc cx\n"
" shl bx, cl\n sar bx, cl\n dec cx\n xchg ax, cx\n cmp bx, dx\n jne .Lpw_unsafe\n fld st(1)\n"
" mov dx, word ptr [ebp+20]\n mov bl, byte ptr [ebp+22]\n and bl, 0x0F\n and dl, 0xF0\n or dl, bl\n ror dx, cl\n"
".Lpw_iWhile:\n dec al\n jl .Lpw_maybeInv\n fmul st(0), st(0)\n shl dx, 1\n jnc .Lpw_iWhile\n fmul st(0), st(2)\n jmp .Lpw_iWhile\n"
".Lpw_maybeInv:\n fstp st(1)\n test byte ptr [ebp+23], 0x80\n fstp st(1)\n jz .Lpw_end\n fld1\n" BF_FDIVRP
".Lpw_end:\n pop ebx\n mov esp, ebp\n pop ebp\n ret\n"
".att_syntax prefix\n"
);
