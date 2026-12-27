#include "Modules/ModuleManager.h"
#if WITH_EDITOR
#include "Misc/CoreDelegates.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
void RunSixPortEditorAudit();
#endif

class FSixPortModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
#if WITH_EDITOR
        if (FParse::Param(FCommandLine::Get(), TEXT("AuditSixPort")))
            FCoreDelegates::OnPostEngineInit.AddStatic(&RunSixPortEditorAudit);
#endif
    }
};
IMPLEMENT_MODULE(FSixPortModule, SixPort)
