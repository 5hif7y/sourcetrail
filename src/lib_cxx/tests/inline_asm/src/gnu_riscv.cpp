long gnu_riscv(long value)
{
	long result;
	__asm__ volatile("addi %0, %1, 1" : "=r"(result) : "r"(value));
	return result;
}
