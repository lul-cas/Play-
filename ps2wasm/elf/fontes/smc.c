#include <kernel.h>
#include <stdio.h>
#include <string.h>

#define JR_RA 0x03E00008
#define RETURN_IMM(value) (0x24020000 | ((value) & 0xFFFF))
#define NOP 0

#define D_CTRL ((volatile u32 *)0x1000E000)
#define D8_CHCR ((volatile u32 *)0x1000D000)
#define D8_MADR ((volatile u32 *)0x1000D010)
#define D8_QWC ((volatile u32 *)0x1000D020)
#define D8_SADR ((volatile u32 *)0x1000D080)
#define SPR ((volatile u32 *)0x70000000)

typedef int (*Function)(void *, u32);

static u32 g_page[1024] __attribute__((aligned(4096)));
static int g_failures = 0;

static void flush(void)
{
	FlushCache(0);
	FlushCache(2);
}

static int call(u32 *code, u32 argument)
{
	return ((Function)code)(code, argument);
}

static void writeReturn(u32 *code, int value)
{
	code[0] = JR_RA;
	code[1] = RETURN_IMM(value);
	code[2] = NOP;
	code[3] = NOP;
}

static void check(const char *name, int actual, int expected)
{
	int passed = actual == expected;
	printf("%s %s: %d, esperado %d\n", passed ? "PASS" : "FAIL", name, actual, expected);
	if(!passed) g_failures++;
}

static void prepare(void)
{
	writeReturn(g_page, 1);
	flush();
	if(call(g_page, 0) != 1) check("preparo", 0, 1);
}

static void storeByte(void)
{
	*(volatile u8 *)&g_page[1] = 2;
}

static void storeHalf(void)
{
	*(volatile u16 *)&g_page[1] = 2;
}

static void storeWord(void)
{
	*(volatile u32 *)&g_page[1] = RETURN_IMM(2);
}

static void storeWordUncached(void)
{
	*(volatile u32 *)(((u32)&g_page[1]) | 0x20000000) = RETURN_IMM(2);
}

static void storeWordUnaligned(void)
{
	u32 value = RETURN_IMM(2);
	asm volatile("swl %0, 3(%1)\n swr %0, 0(%1)\n" : : "r"(value), "r"(&g_page[1]) : "memory");
}

static void storeDouble(void)
{
	u64 value = ((u64)RETURN_IMM(2) << 32) | JR_RA;
	asm volatile("sd %0, 0(%1)\n" : : "r"(value), "r"(g_page) : "memory");
}

static void storeDoubleUnaligned(void)
{
	u64 value = ((u64)RETURN_IMM(2) << 32) | JR_RA;
	asm volatile("sdl %0, 7(%1)\n sdr %0, 0(%1)\n" : : "r"(value), "r"(g_page) : "memory");
}

static u32 g_quad[4] __attribute__((aligned(16))) = {JR_RA, RETURN_IMM(2), NOP, NOP};

static void storeQuad(void)
{
	asm volatile("lq $8, 0(%0)\n sq $8, 0(%1)\n" : : "r"(g_quad), "r"(g_page) : "$8", "memory");
}

static void storeFloat(void)
{
	asm volatile("mtc1 %0, $f1\n nop\n swc1 $f1, 0(%1)\n" : : "r"(RETURN_IMM(2)), "r"(&g_page[1]) : "$f1", "memory");
}

static void storeVector(void)
{
	asm volatile("lqc2 $vf1, 0(%0)\n sqc2 $vf1, 0(%1)\n" : : "r"(g_quad), "r"(g_page) : "memory");
}

static void storeDma(void)
{
	int i;
	for(i = 0; i < 4; i++) SPR[i] = g_quad[i];
	*D_CTRL |= 1;
	*D8_MADR = (u32)g_page & 0x1FFFFFFF;
	*D8_SADR = 0;
	*D8_QWC = 1;
	*D8_CHCR = 0x100;
	while(*D8_CHCR & 0x100)
		;
}

typedef struct
{
	const char *name;
	void (*store)(void);
} STORE;

static const STORE g_stores[] = {
    {"sb", storeByte},
    {"sh", storeHalf},
    {"sw", storeWord},
    {"sw sem cache", storeWordUncached},
    {"swl swr", storeWordUnaligned},
    {"sd", storeDouble},
    {"sdl sdr", storeDoubleUnaligned},
    {"sq", storeQuad},
    {"swc1", storeFloat},
    {"sqc2", storeVector},
    {"dma do scratchpad", storeDma},
};

static void testRepeated(void)
{
	int i, sum = 0;
	for(i = 0; i < 1000; i++)
	{
		writeReturn(g_page, i);
		flush();
		sum += call(g_page, 0);
	}
	check("mil reescritas", sum, 499500);
}

static void testSamePage(void)
{
	int i, sum = 0;
	g_page[0] = 0xAC850104;
	g_page[1] = 0x24880100;
	g_page[2] = 0x01000008;
	g_page[3] = NOP;
	writeReturn(&g_page[0x40], 0);
	flush();
	for(i = 0; i < 100; i++) sum += call(g_page, RETURN_IMM(i));
	check("mesma pagina", sum, 4950);
}

static void testDataBesideCode(void)
{
	int i, sum = 0;
	writeReturn(g_page, 3);
	flush();
	for(i = 0; i < 100000; i++)
	{
		((volatile u32 *)g_page)[0x200 + (i & 0xFF)] = i;
		sum += call(g_page, 0);
	}
	check("dado ao lado do codigo", sum, 300000);
}

int main(void)
{
	u32 i;
	int withFlush;
	char name[64];
	for(withFlush = 1; withFlush >= 0; withFlush--)
	{
		for(i = 0; i < sizeof(g_stores) / sizeof(g_stores[0]); i++)
		{
			if(!withFlush && g_stores[i].store == storeDma) continue;
			prepare();
			g_stores[i].store();
			if(withFlush) flush();
			sprintf(name, "%s, %s FlushCache", g_stores[i].name, withFlush ? "com" : "sem");
			check(name, call(g_page, 0), 2);
		}
	}
	testRepeated();
	testSamePage();
	testDataBesideCode();
	printf("FIM falhas=%d\n", g_failures);
	return 0;
}
