#include "FpToIntTest.h"
#include "MemStream.h"

void CFpToIntTest::Compile(Jitter::CJitter& jitter)
{
	Framework::CMemStream codeStream;
	jitter.SetStream(&codeStream);

	jitter.Begin();
	{
		jitter.MD_PushRel(offsetof(CONTEXT, vectorInput));
		jitter.MD_ToInt32TruncateS();
		jitter.MD_PullRel(offsetof(CONTEXT, vectorOutput));

		for(uint32 i = 0; i < 4; i++)
		{
			jitter.FP_PushRel32(offsetof(CONTEXT, scalarInput) + (i * 4));
			jitter.FP_ToInt32TruncateS();
			jitter.FP_PullRel32(offsetof(CONTEXT, scalarOutput) + (i * 4));
		}
	}
	jitter.End();

	m_function = FunctionType(codeStream.GetBuffer(), codeStream.GetSize());
}

void CFpToIntTest::Run()
{
	static const uint32 inputs[] = {0x4F000000, 0x7F7FFFFF, 0x4EFFFFFF, 0x3FC00000, 0xBFC00000, 0xCEFFFFFF, 0xCF000000, 0xFF7FFFFF};
	static const uint32 outputs[] = {0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFF80, 0x00000001, 0xFFFFFFFF, 0x80000080, 0x80000000, 0x80000000};

	memset(&m_context, 0, sizeof(CONTEXT));
	for(uint32 first = 0; first < 8; first += 4)
	{
		memcpy(m_context.vectorInput, inputs + first, sizeof(m_context.vectorInput));
		memcpy(m_context.scalarInput, inputs + first, sizeof(m_context.scalarInput));
		m_function(&m_context);
		for(uint32 i = 0; i < 4; i++)
		{
			TEST_VERIFY(m_context.vectorOutput[i] == outputs[first + i]);
			TEST_VERIFY(m_context.scalarOutput[i] == outputs[first + i]);
		}
	}
}
