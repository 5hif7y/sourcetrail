// MS-style inline assembly for x86: parsed with LLVM's X86 asm parser.
int ms_x86(int value)
{
	__asm {
		mov eax, value
		add eax, 1
		mov value, eax
	}
	return value;
}
