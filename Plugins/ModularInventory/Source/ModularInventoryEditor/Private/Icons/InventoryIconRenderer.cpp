#include "Icons/InventoryIconRenderer.h"

#include "AssetCompilingManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "ContentStreaming.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInterface.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "ThumbnailRendering/ThumbnailManager.h"

#include "InventoryEditorSettings.h"

namespace
{
	/** The box around the pixels the mesh covers, in frame coordinates from 0 to 1: X to the right, Y down. Invalid when nothing rendered. */
	FBox2D FindSilhouette(const TArray<FLinearColor>& Pixels, FIntPoint Size)
	{
		FBox2D Silhouette(ForceInit);
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				// Scene color captures store inverse opacity in alpha.
				if (Pixels[Y * Size.X + X].A < 0.99f)
				{
					Silhouette += FVector2D(X, Y);
					Silhouette += FVector2D(X + 1, Y + 1);
				}
			}
		}

		if (Silhouette.bIsValid)
		{
			Silhouette.Min /= FVector2D(Size);
			Silhouette.Max /= FVector2D(Size);
		}
		return Silhouette;
	}

	/** What the camera sees of Source from where it stands, read back from Target as linear pixels. Empty when it can't be read. */
	TArray<FLinearColor> ReadCapture(USceneCaptureComponent2D& Camera, ESceneCaptureSource Source, UTextureRenderTarget2D& Target, FIntPoint Size)
	{
		if (Target.SizeX != Size.X || Target.SizeY != Size.Y)
		{
			Target.InitAutoFormat(Size.X, Size.Y);
		}

		Camera.CaptureSource = Source;
		Camera.TextureTarget = &Target;
		Camera.CaptureScene();

		TArray<FLinearColor> Pixels;
		FTextureRenderTargetResource* Resource = Target.GameThread_GetRenderTargetResource();
		if (!Resource || !Resource->ReadLinearColorPixels(Pixels) || Pixels.Num() != Size.X * Size.Y)
		{
			Pixels.Reset();
		}
		return Pixels;
	}
}

FInventoryIconRenderer::FInventoryIconRenderer()
	: PreviewScene(FPreviewScene::ConstructionValues()
		.SetLightBrightness(0.0f)
		.SetCreatePhysicsScene(false)
		.SetTransactional(false))
{
	PreviewScene.SetSkyCubemap(UThumbnailManager::Get().AmbientCubemap);
	PreviewScene.UpdateCaptureContents();

	MeshComponent = NewObject<UStaticMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient);
	PreviewScene.AddComponent(MeshComponent, FTransform::Identity);

	RenderTarget.Reset(NewObject<UTextureRenderTarget2D>(GetTransientPackage(), NAME_None, RF_Transient));
	RenderTarget->RenderTargetFormat = RTF_RGBA16f;
	RenderTarget->InitAutoFormat(64, 64);

	DepthTarget.Reset(NewObject<UTextureRenderTarget2D>(GetTransientPackage(), NAME_None, RF_Transient));
	DepthTarget->RenderTargetFormat = RTF_RGBA32f;
	DepthTarget->InitAutoFormat(64, 64);

	CaptureComponent = NewObject<USceneCaptureComponent2D>(GetTransientPackage(), NAME_None, RF_Transient);
	CaptureComponent->CaptureSource = SCS_SceneColorHDR;
	CaptureComponent->bCaptureEveryFrame = false;
	CaptureComponent->bCaptureOnMovement = false;
	CaptureComponent->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	CaptureComponent->ShowOnlyComponent(MeshComponent);
	CaptureComponent->TextureTarget = RenderTarget.Get();

	// Lumen needs several frames to settle, and every icon is a single frame.
	FPostProcessSettings& PostProcess = CaptureComponent->PostProcessSettings;
	PostProcess.bOverride_DynamicGlobalIlluminationMethod = true;
	PostProcess.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	PostProcess.bOverride_ReflectionMethod = true;
	PostProcess.ReflectionMethod = EReflectionMethod::None;

	PreviewScene.AddComponent(CaptureComponent, FTransform::Identity);
}

void FInventoryIconRenderer::SetMesh(UStaticMesh* Mesh)
{
	MeshComponent->SetStaticMesh(Mesh);
	WaitUntilDrawable();
	bFirstDraw = true;
	bHasCaptures = false;
}

bool FInventoryIconRenderer::WaitUntilDrawable()
{
	// Meshes, textures and shaders build in the background. Some only start once the mesh's render state is built, such as the shaders for
	// a use its materials haven't had before, like Nanite; that render state then shows the default material, so it's built again.
	constexpr int32 MaxRebuilds = 3;
	UWorld* World = PreviewScene.GetWorld();
	bool bCompiled = false;
	for (int32 Rebuild = 0; ; ++Rebuild)
	{
		MeshComponent->MarkRenderStateDirty();
		World->SendAllEndOfFrameUpdates();
		FlushRenderingCommands();

		if (Rebuild == MaxRebuilds || FAssetCompilingManager::Get().GetNumRemainingAssets() == 0)
		{
			break;
		}
		FAssetCompilingManager::Get().FinishAllCompilation();
		bCompiled = true;
	}

	StreamInTextures();
	return bCompiled;
}

void FInventoryIconRenderer::StreamInTextures()
{
	TArray<UTexture*> Textures;
	MeshComponent->GetUsedTextures(Textures, EMaterialQualityLevel::Num);

	TArray<UTexture2D*> Streamed;
	for (UTexture* Texture : Textures)
	{
		if (UTexture2D* Texture2D = Cast<UTexture2D>(Texture))
		{
			Texture2D->SetForceMipLevelsToBeResident(30.0f);
			Streamed.Add(Texture2D);
		}
	}

	// A texture loaded since the streamer last updated isn't known to it until it updates again, and nothing updates it while icons
	// render, so waiting on the texture alone would leave it at the low resolution it loaded at. So the streamer updates now, taking in
	// every texture, then each of these is waited for until it's fully in.
	IStreamingManager::Get().UpdateResourceStreaming(0.0f, /*bProcessEverything*/ true);
	IStreamingManager::Get().BlockTillAllRequestsFinished(5.0f);
	for (UTexture2D* Texture : Streamed)
	{
		Texture->WaitForStreaming();
	}
}

UStaticMesh* FInventoryIconRenderer::GetMesh() const
{
	return MeshComponent->GetStaticMesh();
}

bool FInventoryIconRenderer::Uses(const UObject* Object) const
{
	const UStaticMesh* Mesh = GetMesh();
	if (!Object || !Mesh)
	{
		return false;
	}
	if (Object == Mesh)
	{
		return true;
	}

	if (Cast<UMaterialInterface>(Object))
	{
		TArray<UMaterialInterface*> Materials;
		MeshComponent->GetUsedMaterials(Materials);
		for (const UMaterialInterface* Material : Materials)
		{
			// A material instance changes with any of the materials it's made from.
			while (Material)
			{
				if (Material == Object)
				{
					return true;
				}
				const UMaterialInstance* Instance = Cast<UMaterialInstance>(Material);
				Material = Instance ? Instance->Parent.Get() : nullptr;
			}
		}
		return false;
	}

	if (Cast<UTexture>(Object))
	{
		TArray<UTexture*> Textures;
		MeshComponent->GetUsedTextures(Textures, EMaterialQualityLevel::Num);
		return Textures.Contains(Object);
	}
	return false;
}

TArray<FColor> FInventoryIconRenderer::Render(const FInventoryIconFraming& Framing, const FInventoryIconItemLook& ItemLook, const UInventoryIconStyle& Style,
	FIntPoint ImageSize, uint32 Seed, EInventoryIconRender Mode)
{
	if (!GetMesh() || ImageSize.X < 1 || ImageSize.Y < 1)
	{
		return {};
	}

	FCaptureSetup Setup;
	Setup.Framing = Framing;
	Setup.ImageSize = ImageSize;
	Setup.Supersampling = Mode == EInventoryIconRender::Draft ? 1 : FMath::Clamp(GetDefault<UInventoryEditorSettings>()->Supersampling, 1, 4);
	Setup.bWithSurface = Mode != EInventoryIconRender::Unstyled && Style.UsesSurface();
	Setup.FieldOfView = Style.FieldOfView;
	Setup.Padding = Style.Padding;
	Setup.ShadowReach = Style.GetShadowReach();
	Setup.AmbientIntensity = Style.AmbientIntensity;
	Setup.Lights = Style.Lights;

	// Pictures that hold the mesh's surface serve a render that doesn't ask for it just as well.
	FCaptureSetup WithSurface = Setup;
	WithSurface.bWithSurface = true;
	if (!bHasCaptures || !(CaptureSetup == Setup || CaptureSetup == WithSurface))
	{
		bHasCaptures = TakeCaptures(Setup);
		CaptureSetup = Setup;
	}
	if (!bHasCaptures)
	{
		return {};
	}

	return Mode == EInventoryIconRender::Unstyled
		? InventoryIconImage::DevelopUnstyled(Captures, Style)
		: InventoryIconImage::Develop(Captures, Style, ItemLook, Seed);
}

bool FInventoryIconRenderer::TakeCaptures(const FCaptureSetup& Setup)
{
	const UStaticMesh* Mesh = GetMesh();
	ApplyLighting(Setup);

	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const FQuat Rotation(Setup.Framing.Rotation);
	MeshComponent->SetWorldLocationAndRotation(-Rotation.RotateVector(Bounds.Origin), Rotation);

	const FIntPoint ImageSize = Setup.ImageSize;
	const FIntPoint RenderSize = ImageSize * Setup.Supersampling;
	const double Aspect = static_cast<double>(ImageSize.X) / ImageSize.Y;

	// First far enough back that the bounding sphere fits the narrower side, then narrowed to the silhouette that actually rendered.
	double Tangent = FMath::Tan(FMath::DegreesToRadians(static_cast<double>(Setup.FieldOfView)) * 0.5);
	const double NarrowTangent = FMath::Min(Tangent, Tangent / Aspect);
	const double Distance = FMath::Max(Bounds.SphereRadius, 1.0) * FMath::Sqrt(1.0 + 1.0 / FMath::Square(NarrowTangent));
	FVector2D Shift = FVector2D::ZeroVector;

	TArray<FLinearColor> FirstPass = Capture(RenderSize, Distance, Shift, Tangent);
	if (bFirstDraw && !FirstPass.IsEmpty())
	{
		// Drawing a mesh for the first time can ask for more still. If anything had to be compiled, the first draw may have shown the default
		// material, whose outline differs from a masked material's, so it's drawn again.
		bFirstDraw = false;
		if (WaitUntilDrawable())
		{
			FirstPass = Capture(RenderSize, Distance, Shift, Tangent);
		}
	}
	if (FirstPass.IsEmpty())
	{
		return false;
	}

	const FBox2D Silhouette = FindSilhouette(FirstPass, RenderSize);
	if (Silhouette.bIsValid)
	{
		const FVector2D FirstFrameSize(2.0 * Distance * Tangent, 2.0 * Distance * Tangent / Aspect);
		const FVector2D SilhouetteCenter = (Silhouette.GetCenter() - FVector2D(0.5, 0.5)) * FirstFrameSize;
		const FVector2D SilhouetteSize = Silhouette.GetSize() * FirstFrameSize;
		Shift += FVector2D(SilhouetteCenter.X, -SilhouetteCenter.Y);
		Tangent = FMath::Max(SilhouetteSize.X, SilhouetteSize.Y * Aspect) / (2.0 * Distance);
	}

	// The margin on each side, as a fraction of the frame: Padding's, and the shadow's reach on the icon's shorter side, so the shadow isn't cut off.
	const double PaddingMargin = Setup.Padding / (1.0 + 2.0 * Setup.Padding);
	const double ShadowMargin = Setup.ShadowReach / FMath::Min(ImageSize.X, ImageSize.Y);
	const double Margin = FMath::Min(PaddingMargin + ShadowMargin, 0.4);
	Tangent *= 1.0 / (1.0 - 2.0 * Margin) / FMath::Max(Setup.Framing.Zoom, 0.01f);
	const FVector2D FrameSize(2.0 * Distance * Tangent, 2.0 * Distance * Tangent / Aspect);
	Shift -= FVector2D(Setup.Framing.Offset.X, -Setup.Framing.Offset.Y) * FrameSize;

	// The first pass is as large as the final one, and isn't needed any more.
	FirstPass.Empty();
	TArray<FLinearColor> FinalPass = Capture(RenderSize, Distance, Shift, Tangent);
	if (FinalPass.IsEmpty())
	{
		return false;
	}

	Captures = InventoryIconImage::FCaptures();
	Captures.ImageSize = ImageSize;
	Captures.Supersampling = Setup.Supersampling;
	Captures.Color = MoveTemp(FinalPass);
	Captures.Distance = static_cast<float>(Distance);
	Captures.HalfWidthTangent = static_cast<float>(Tangent);

	if (Setup.bWithSurface)
	{
		// Two more pictures from where the camera stands: how far away the mesh is, and which way it faces. Neither is lit, tone mapped or
		// post processed, so they hold plain numbers.
		const TArray<FLinearColor> DepthPass = ReadCapture(*CaptureComponent, SCS_SceneDepth, *DepthTarget, RenderSize);
		Captures.Depth.Reserve(DepthPass.Num());
		for (const FLinearColor& Sample : DepthPass)
		{
			Captures.Depth.Add(Sample.R);
		}

		// Normals come in world space. Seen from the camera, which looks along X with Z up, world Y is to the right and world X is away.
		const TArray<FLinearColor> NormalPass = ReadCapture(*CaptureComponent, SCS_Normal, *RenderTarget, RenderSize);
		Captures.Normals.Reserve(NormalPass.Num());
		for (const FLinearColor& Sample : NormalPass)
		{
			Captures.Normals.Add(FVector3f(Sample.G, Sample.B, -Sample.R));
		}
	}
	return true;
}

void FInventoryIconRenderer::ApplyLighting(const FCaptureSetup& Setup)
{
	PreviewScene.SetSkyBrightness(Setup.AmbientIntensity);

	while (Lights.Num() < Setup.Lights.Num())
	{
		UDirectionalLightComponent* Light = NewObject<UDirectionalLightComponent>(GetTransientPackage(), NAME_None, RF_Transient);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(false);
		PreviewScene.AddComponent(Light, FTransform::Identity);
		Lights.Add(Light);
	}

	for (int32 Index = 0; Index < Lights.Num(); ++Index)
	{
		const FInventoryIconLight* LightSettings = Setup.Lights.IsValidIndex(Index) ? &Setup.Lights[Index] : nullptr;
		Lights[Index]->SetIntensity(LightSettings ? LightSettings->Intensity : 0.0f);
		if (LightSettings)
		{
			Lights[Index]->SetWorldRotation(LightSettings->Direction);
			Lights[Index]->SetLightColor(LightSettings->Color);
		}
	}
}

TArray<FLinearColor> FInventoryIconRenderer::Capture(FIntPoint Size, double Distance, const FVector2D& Shift, double HalfWidthTangent)
{
	CaptureComponent->SetWorldLocation(FVector(-Distance, Shift.X, Shift.Y));
	CaptureComponent->FOVAngle = static_cast<float>(FMath::RadiansToDegrees(2.0 * FMath::Atan(HalfWidthTangent)));
	return ReadCapture(*CaptureComponent, SCS_SceneColorHDR, *RenderTarget, Size);
}
