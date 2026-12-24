#pragma once

#include "toshi/kernel/TKernelInterface.h"

// The kernel the portable game code runs on in a test. One at a time.
class TestGameKernel
{
public:
	TestGameKernel();
	~TestGameKernel();
	TestGameKernel(const TestGameKernel&) = delete;
	TestGameKernel& operator=(const TestGameKernel&) = delete;

	Toshi::TKernelInterface* operator->() const { return m_pKernel; }

private:
	Toshi::TKernelInterface* m_pKernel;
};
