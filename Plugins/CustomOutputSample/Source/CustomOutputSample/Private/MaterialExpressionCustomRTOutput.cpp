#include "MaterialExpressionCustomRTOutput.h"
#if WITH_EDITOR
#include "MaterialCompiler.h"
#endif

UMaterialExpressionCustomRTOutput::UMaterialExpressionCustomRTOutput(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
#if WITH_EDITORONLY_DATA
    MenuCategories.Add(NSLOCTEXT("CustomOutputSample", "Category", "Custom Output Sample"));
    Outputs.Reset();
#endif
}
#if WITH_EDITOR
int32 UMaterialExpressionCustomRTOutput::Compile(FMaterialCompiler* Compiler, int32 OutputIndex)
{
    if (!Color.GetTracedInput().Expression)
        return Compiler->Errorf(TEXT("Custom RT Output requires Color"));
    const int32 Code = Compiler->ValidCast(Color.Compile(Compiler), MCT_Float3);
    return Code == INDEX_NONE ? INDEX_NONE : Compiler->CustomOutput(this, OutputIndex, Code);
}
void UMaterialExpressionCustomRTOutput::GetCaption(TArray<FString>& OutCaptions) const
{
    OutCaptions.Add(TEXT("Custom RT Output"));
}
#endif
