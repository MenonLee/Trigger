// [외부: https://dev.epicgames.com/documentation/en-us/unreal-engine/ | UE template] 시작 - UE 기본 틀·수정분 혼재
// [AI: ChatGPT/Codex] 시작 - 프로젝트 설정 변경 포함
// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;
using System.Collections.Generic;

public class TriggerEditorTarget : TargetRules
{
	public TriggerEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V6;

		ExtraModuleNames.AddRange( new string[] { "Study02" } );
	}
}
// [AI] 끝
// [외부] 끝
