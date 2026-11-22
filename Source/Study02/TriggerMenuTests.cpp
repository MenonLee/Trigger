#include "TriggerMenu.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTriggerMenuValidation, "Trigger.Menu.InputValidation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTriggerMenuValidation::RunTest(const FString&)
{
    TestTrue(TEXT("IPv4"), UTriggerSessions::ValidAddress(TEXT("192.168.0.2")));
    TestTrue(TEXT("IPv4 port"), UTriggerSessions::ValidAddress(TEXT("127.0.0.1:7777")));
    for (const FString& Input : {TEXT(""),TEXT("127.0.0"),TEXT("256.0.0.1"),TEXT("1.2.3.4:0"),TEXT("1.2.3.4:65536"),TEXT("1.2.3.4?game=Other"),TEXT("1.2.3.4:"),TEXT("-1.2.3.4")})
        TestFalse(*Input, UTriggerSessions::ValidAddress(Input));
    TestEqual(TEXT("fallback"), UTriggerSessions::CleanName(TEXT("  "),TEXT("PLAYER")), FString(TEXT("PLAYER")));
    TestEqual(TEXT("length"), UTriggerSessions::CleanName(FString::ChrN(40,'A'),TEXT("PLAYER")).Len(), 24);
    TestEqual(TEXT("no travel options"), UTriggerSessions::CleanName(TEXT("Kim?&/\\=%"),TEXT("PLAYER")), FString(TEXT("Kim")));
    TestEqual(TEXT("Korean retained"), UTriggerSessions::CleanName(TEXT("  트리거  "),TEXT("PLAYER")), FString(TEXT("트리거")));
    return true;
}
#endif
