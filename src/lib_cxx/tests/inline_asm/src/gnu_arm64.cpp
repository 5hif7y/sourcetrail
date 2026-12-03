unsigned long gnu_arm64(unsigned long value)
{
	unsigned long result;
	__asm__ volatile("add %0, %1, #1" : "=r"(result) : "r"(value));
	return result;
}
