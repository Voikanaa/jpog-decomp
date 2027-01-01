#pragma once

#include "common/layout.h"
#include "toshi/application/TApplication.h"

class ADummyTask;
class ARootTask;

// The game's application object (SimJP.exe: AApplication, global g_oTheApp). OnCreate prepares
// the engine (string pool, free lists, locales, GUI modules), builds the task tree (five
// ADummyTask groups and ARootTask, which brings up the game) and OnDestroy tears it down.
class AApplication : public Toshi::TApplication
{
public:
	AApplication();
	AApplication(const AApplication& other);
	~AApplication() override;
	AApplication& operator=(AApplication& other);

	bool OnCreate(int argc, char** const argv) override;
	bool OnDestroy() override;

	ARootTask* GetRootTask() const;
	ADummyTask* GetInputRootTask() const;
	ADummyTask* GetUpdate1RootTask() const;
	ADummyTask* GetUpdate2RootTask() const;
	ADummyTask* GetUpdate3RootTask() const;
	ADummyTask* GetRenderRootTask() const;

private:
	ARootTask* m_pRootTask;
	ADummyTask* m_pInputTask;
	ADummyTask* m_pUpdate1Task;
	ADummyTask* m_pUpdate2Task;
	ADummyTask* m_pUpdate3Task;
	ADummyTask* m_pRenderTask;
};

JPOG_ASSERT_SIZE(AApplication, 0x34);

extern AApplication g_oTheApp;
