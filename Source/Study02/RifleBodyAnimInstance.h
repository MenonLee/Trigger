// [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "RifleBodyAnimInstance.generated.h"

UCLASS(Transient)
class STUDY02_API URifleBodyAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    URifleBodyAnimInstance();
    UPROPERTY() TArray<TObjectPtr<UAnimSequence>> MovementAnimations;
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};
// [AI] 끝
