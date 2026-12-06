#include "CustomOutputBlueprintLibrary.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "TextureResource.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "SceneInterface.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialRenderProxy.h"
#include "MaterialShared.h"
#include "MaterialShader.h"
#include "MeshPassProcessor.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderTargetPool.h"
#include "RenderingThread.h"
#include "ShaderParameterStruct.h"
#include "RHICommandList.h"

DEFINE_LOG_CATEGORY_STATIC(LogCustomOutputSample, Log, All);

BEGIN_GLOBAL_SHADER_PARAMETER_STRUCT(FCustomRTParameters, )
    SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutputTexture)
END_GLOBAL_SHADER_PARAMETER_STRUCT()
IMPLEMENT_GLOBAL_SHADER_PARAMETER_STRUCT(FCustomRTParameters, "CustomRTParameters");

BEGIN_SHADER_PARAMETER_STRUCT(FCustomRTPassParameters, )
    SHADER_PARAMETER_RDG_UNIFORM_BUFFER(FCustomRTParameters, CustomRTParameters)
END_SHADER_PARAMETER_STRUCT()

class FCustomRTCS : public FMaterialShader
{
    DECLARE_SHADER_TYPE(FCustomRTCS, Material);
public:
    FCustomRTCS() = default;
    explicit FCustomRTCS(const ShaderMetaType::CompiledShaderInitializerType& Initializer)
        : FMaterialShader(Initializer) {}
    static bool ShouldCompilePermutation(const FMaterialShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5)
            && Parameters.MaterialParameters.MaterialDomain == MD_Surface
            && Parameters.MaterialParameters.BlendMode == BLEND_Opaque;
    }
};
IMPLEMENT_MATERIAL_SHADER_TYPE(, FCustomRTCS, TEXT("/Plugin/CustomOutputSample/Private/CustomOutputSample.usf"), TEXT("MainCS"), SF_Compute);

bool UCustomOutputBlueprintLibrary::DrawCustomOutputToRT(UObject* WorldContextObject, UMaterialInterface* Material, UTextureRenderTarget2D* RenderTarget)
{
    if (!IsInGameThread() || !IsValid(Material) || !IsValid(RenderTarget) || !GEngine)
        return false;
    UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
    if (!World || !World->Scene || World->GetFeatureLevel() < ERHIFeatureLevel::SM5)
        return false;
    if (Material->GetBlendMode() != BLEND_Opaque)
    {
        UE_LOG(LogCustomOutputSample, Warning, TEXT("Only opaque materials are supported."));
        return false;
    }
    if (RenderTarget->GetFormat() != PF_FloatRGBA || RenderTarget->SizeX <= 0 || RenderTarget->SizeY <= 0 || RenderTarget->bAutoGenerateMips)
    {
        UE_LOG(LogCustomOutputSample, Warning, TEXT("Use a valid RGBA16f render target with Auto Generate Mips disabled."));
        return false;
    }
    const FMaterialRenderProxy* Proxy = Material->GetRenderProxy();
    FTextureRenderTargetResource* Resource = RenderTarget->GameThread_GetRenderTargetResource();
    if (!Proxy || !Resource) return false;
    const FIntPoint Extent(RenderTarget->SizeX, RenderTarget->SizeY);
    const auto FeatureLevel = World->GetFeatureLevel();
    const FSceneInterface* Scene = World->Scene;
    bool bSubmitted = false;
    ENQUEUE_RENDER_COMMAND(CustomRTDraw)([Proxy, Resource, Extent, FeatureLevel, Scene, &bSubmitted](FRHICommandListImmediate& RHICmdList)
    {
        const FMaterial* Mat = Proxy->GetMaterialNoFallback(FeatureLevel);
        const FMaterialShaderMap* Map = Mat ? Mat->GetRenderingThreadShaderMap() : nullptr;
        if (!Map)
        {
            UE_LOG(LogCustomOutputSample, Warning, TEXT("Material shader map not ready. Wait for shaders to compile."));
            return;
        }
        const TShaderRef<FCustomRTCS> Shader = Map->GetShader<FCustomRTCS>(0);
        if (!Shader.IsValid())
        {
            UE_LOG(LogCustomOutputSample, Warning, TEXT("Custom RT shader missing. Use an Opaque Surface material and recompile."));
            return;
        }
        FTextureRHIRef Target = Resource->GetRenderTargetTexture();
        if (!Target.IsValid()) return;
        FRDGBuilder Graph(RHICmdList);
        FRDGTextureRef Dest = Graph.RegisterExternalTexture(CreateRenderTarget(Target, TEXT("CustomRT.Destination")));
        FRDGTextureRef Temp = Graph.CreateTexture(FRDGTextureDesc::Create2D(Extent, PF_FloatRGBA, FClearValueBinding::None, TexCreate_ShaderResource | TexCreate_UAV), TEXT("CustomRT.Work"));
        auto* Uniform = Graph.AllocParameters<FCustomRTParameters>();
        Uniform->OutputTexture = Graph.CreateUAV(Temp);
        auto* Pass = Graph.AllocParameters<FCustomRTPassParameters>();
        Pass->CustomRTParameters = Graph.CreateUniformBuffer(Uniform);
        Graph.AddPass(RDG_EVENT_NAME("CustomOutputSample %dx%d", Extent.X, Extent.Y), Pass, ERDGPassFlags::Compute,
            [Pass, Shader, Proxy, Mat, Scene, FeatureLevel, Extent](FRHIComputeCommandList& Cmd)
            {
                FMeshProcessorShaders Shaders;
                Shaders.ComputeShader = Shader;
                FMeshDrawShaderBindings Bindings;
                Bindings.Initialize(Shaders);
                FMeshDrawSingleShaderBindings Single = Bindings.GetSingleShaderBindings(SF_Compute);
                Single.Add(Shader->GetUniformBufferParameter<FCustomRTParameters>(), Pass->CustomRTParameters->GetRHI());
                Shader->GetShaderBindings(Scene, FeatureLevel, *Proxy, *Mat, Single);
                FRHIComputeShader* CS = Shader.GetComputeShader();
                SetComputePipelineState(Cmd, CS);
                Bindings.SetOnCommandList(Cmd, CS, nullptr);
                Cmd.DispatchComputeShader(FMath::DivideAndRoundUp(Extent.X, 8), FMath::DivideAndRoundUp(Extent.Y, 8), 1);
            });
        AddCopyTexturePass(Graph, Temp, Dest);
        Graph.SetTextureAccessFinal(Dest, ERHIAccess::SRVMask);
        Graph.Execute();
        bSubmitted = true;
    });
    // Intentional for a one-shot sample; keeps UObject-owned resources alive until submission.
    FlushRenderingCommands();
    return bSubmitted;
}
