#include "Modules/ModuleManager.h"
#if WITH_EDITOR
#include "Misc/CoreDelegates.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
void RunSixPortEditorAudit();
class FSixPortModule final : public FDefaultModuleImpl
{
public:
    virtual void StartupModule() override
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("AuditSixPort")))
            FCoreDelegates::OnPostEngineInit.AddStatic(&RunSixPortEditorAudit);
    }
};
IMPLEMENT_MODULE(FSixPortModule, SixPort)
#else
IMPLEMENT_MODULE(FDefaultModuleImpl, SixPort)
#endif

