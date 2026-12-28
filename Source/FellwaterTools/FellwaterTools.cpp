#include "CoreMinimal.h"
#include "HAL/Thread.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"
#include "ShaderCompiler.h"
#include <atomic>

class FFellwaterToolsModule final : public IModuleInterface
{
public:
    void StartupModule() override
    {
        if (IsRunningCommandlet() && GShaderCompilingManager && FParse::Param(FCommandLine::Get(), TEXT("FellCacheProgress")))
        {
            // The DDC wait loop stops ticking cook objects and logs only every
            // 1,000 jobs. Sample the thread-safe outstanding job counter here.
            FCoreDelegates::OnPreExit.AddRaw(this, &FFellwaterToolsModule::StopReporter);
            Reporter = FThread(TEXT("FellCacheProgress"), [this, Compiler = GShaderCompilingManager]()
            {
                int32 Previous = 0;
                while (!bStopping.load())
                {
                    const int32 Pending = Compiler->GetNumOutstandingJobs();
                    if (Pending != Previous)
                    {
                        UE_LOG(LogTemp, Display, TEXT("FellCache: %d shader jobs remaining"), Pending);
                        Previous = Pending;
                    }
                    FPlatformProcess::Sleep(0.25f);
                }
            }, 0, TPri_BelowNormal);
        }
    }

    void ShutdownModule() override
    {
        FCoreDelegates::OnPreExit.RemoveAll(this);
        StopReporter();
    }

private:
    void StopReporter()
    {
        // OnPreExit runs before the engine deletes its shader manager.
        bStopping.store(true);
        if (Reporter.IsJoinable()) { Reporter.Join(); }
    }

    std::atomic<bool> bStopping{false};
    FThread Reporter;
};

IMPLEMENT_MODULE(FFellwaterToolsModule, FellwaterTools)
