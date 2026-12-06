#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CustomOutputBlueprintLibrary.generated.h"
class UMaterialInterface;
class UTextureRenderTarget2D;
UCLASS()
class CUSTOMOUTPUTSAMPLE_API UCustomOutputBlueprintLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    // Synchronous diagnostic sample: waits for render-thread submission, not GPU readback.
    UFUNCTION(BlueprintCallable, Category="Custom Output Sample", meta=(WorldContext="WorldContextObject"))
    static bool DrawCustomOutputToRT(UObject* WorldContextObject, UMaterialInterface* Material, UTextureRenderTarget2D* RenderTarget);
};
