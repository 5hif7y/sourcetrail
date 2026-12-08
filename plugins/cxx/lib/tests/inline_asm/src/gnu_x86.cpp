// GNU-style inline assembly: only the constraints are checked (clang::TargetInfo).
int gnu_x86(int value)
{
	int result;
	__asm__ volatile("lea 1(%1), %0" : "=r"(result) : "r"(value));
	return result;
}
