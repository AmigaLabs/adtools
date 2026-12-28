/* A simple test for the so-called baserel features of an AmigaOS4 compiler.
 *
 * It shall produce following output
 *
 * ```stdout
 * .data
 * 3722304989
 * 4008636142
 * .bss
 * 2271560481
 * 305419896
 * ```
 */

#include "common.h"

/******************************************************************************/

int bss[60000];
int data[60000] =
{
	1,2,3,4,5,6,7,8,9,10
};

/******************************************************************************/

void write_to_global_bss(void)
{
	bss[50000] = 2271560481; /* 0x87654321; */
}

__attribute__((baserel_restore, noinline))
void write_to_global_bss_with_restore(void )
{
	bss[59999] = 305419896; /* 0x12345678; */
}

/******************************************************************************/

void write_to_global_data(void)
{
	data[50000] = 3722304989; /* 0xDDDDDDDD; */
}

__attribute__((baserel_restore))
void write_to_global_data_with_restore(void)
{
	data[59999] = 4008636142; /* 0xEEEEEEEE; */
}

/******************************************************************************/

/* Keep the simulated data space after the actual .bss.  Use the linked
 * symbols to account for padding and the leading word in binutils 2.47. */
__attribute__((force_no_baserel, section(".bss.test")))
volatile int all_data[120016];
extern int linked_data[] asm("data") __attribute__((force_no_baserel));
extern int linked_bss[] asm("bss") __attribute__((force_no_baserel));
extern int _DATA_BASE_[] __attribute__((force_no_baserel));

#define OFFSET(sym) (((unsigned)(sym) - (unsigned)_DATA_BASE_) / sizeof(int))

/******************************************************************************/

__attribute__((baserel_restore))
void _start(void)
{
	init_mmu();

	write_to_global_bss();
	write_to_global_bss_with_restore();

	write_to_global_data();
	write_to_global_data_with_restore();
	asm volatile ("" : : : "memory");

	/* Read back the relocated .data and .bss independently of r2. */
	puts(".data\n");
	putuint(all_data[OFFSET(linked_data) + 50000]);
	putchar('\n');
	putuint(all_data[OFFSET(linked_data) + 59999]);
	putchar('\n');

	/* That's part of the .bss section */
	puts(".bss\n");
	putuint(all_data[OFFSET(linked_bss) + 50000]);
	putchar('\n');
	putuint(all_data[OFFSET(linked_bss) + 59999]);
	putchar('\n');

	while(1);
}

/******************************************************************************/

void __baserel_get_addr(void)
{
	volatile int *d = all_data;
	asm volatile ("mr 2, %0" : : "r"(d));
}
