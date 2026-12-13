// [외부: https://dev.epicgames.com/documentation/en-us/unreal-engine/ | UE template] 시작 - UE 기본 틀·수정분 혼재
// [AI: ChatGPT/Codex] 시작 - 프로젝트 설정 변경 포함
// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class Study02 : ModuleRules
{
	public Study02(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "PhysicsCore" });

		PrivateDependencyModuleNames.AddRange(new string[] { "AnimationCore", "EnhancedInput", "SlateCore", "Slate", "OnlineSubsystem", "OnlineSubsystemUtils", "AIModule", "NavigationSystem", "Niagara" });
		DynamicallyLoadedModuleNames.Add("OnlineSubsystemNull");
		RuntimeDependencies.Add("$(ProjectDir)/Content/Slate/Fonts/*", StagedFileType.UFS);

		RuntimeDependencies.Add("$(ProjectDir)/Content/Slate/GoldenRadio/*.png", StagedFileType.UFS);

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
// [AI] 끝
// [외부] 끝
