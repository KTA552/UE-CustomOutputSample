#pragma once
#include "CoreMinimal.h"
#include "Materials/MaterialExpressionCustomOutput.h"
#include "MaterialExpressionIO.h"
#include "MaterialExpressionCustomRTOutput.generated.h"

UCLASS(meta=(DisplayName="Custom RT Output"))
class CUSTOMOUTPUTSAMPLE_API UMaterialExpressionCustomRTOutput : public UMaterialExpressionCustomOutput
{
    GENERATED_BODY()
public:
    UMaterialExpressionCustomRTOutput(const FObjectInitializer& ObjectInitializer);
    UPROPERTY(meta=(RequiredInput="true"))
    FExpressionInput Color;
#if WITH_EDITOR
    virtual int32 Compile(FMaterialCompiler* Compiler, int32 OutputIndex) override;
    virtual void GetCaption(TArray<FString>& OutCaptions) const override;
    virtual EMaterialValueType GetInputValueType(int32 InputIndex) override { return MCT_Float3; }
    virtual FExpressionInput* GetInput(int32 InputIndex) override { return InputIndex == 0 ? &Color : nullptr; }
#endif
    virtual int32 GetNumOutputs() const override { return 1; }
    virtual FString GetFunctionName() const override { return TEXT("GetCustomRTColor"); }
    virtual FString GetDisplayName() const override { return TEXT("Custom RT Output"); }
};
