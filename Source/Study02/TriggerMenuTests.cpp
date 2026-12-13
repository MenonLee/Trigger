// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#include "TriggerMenu.h"
#include "TriggerMatch.h"
#include "TriggerCombatArea.h"
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTriggerRoomTransport, "Trigger.Menu.RoomTransport", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTriggerRoomTransport::RunTest(const FString&)
{
    const bool EOS = GetDefault<UTriggerSessions>()->UsesEOS();
    int32 Matches = 0;
    for (const FNetDriverDefinition& Driver : GEngine->NetDriverDefinitions)
    {
        if (Driver.DefName != NAME_GameNetDriver) continue;
        ++Matches;
        TestEqual(TEXT("Room discovery and game transport use the same profile"), Driver.DriverClassName,
            FName(EOS ? TEXT("/Script/SocketSubsystemEOS.NetDriverEOS") : TEXT("/Script/OnlineSubsystemUtils.IpNetDriver")));
    }
    TestEqual(TEXT("One game driver"), Matches, 1);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTriggerAreaRules, "Trigger.Match.CombatArea", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTriggerAreaRules::RunTest(const FString&)
{
    const TArray<FVector2D> Area={{0,0},{100,0},{100,40},{40,40},{40,100},{0,100}};
    TestTrue(TEXT("Interior"),ATriggerCombatArea::ContainsPolygon(Area,{20,20}));
    TestTrue(TEXT("Boundary counts as inside"),ATriggerCombatArea::ContainsPolygon(Area,{0,40}));
    TestFalse(TEXT("Outside"),ATriggerCombatArea::ContainsPolygon(Area,{-10,20}));
    TestFalse(TEXT("Concave cutout is outside"),ATriggerCombatArea::ContainsPolygon(Area,{80,80}));
    TestFalse(TEXT("Incomplete polygon is not a playable area"),ATriggerCombatArea::ContainsPolygon({{0,0}},{0,0}));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTriggerMatchRules, "Trigger.Match.EndConditions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTriggerMatchRules::RunTest(const FString&)
{
    TestFalse(TEXT("Continue below target while time remains"),ATriggerMatchState::ShouldFinish(29,30,.01));
    TestTrue(TEXT("Target kill ends immediately"),ATriggerMatchState::ShouldFinish(30,30,500));
    TestTrue(TEXT("Time limit ends even a scoreless match"),ATriggerMatchState::ShouldFinish(0,30,0));
    TestTrue(TEXT("Delayed tick still ends match"),ATriggerMatchState::ShouldFinish(1,30,-1));
    return true;
}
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
// [AI] 끝
