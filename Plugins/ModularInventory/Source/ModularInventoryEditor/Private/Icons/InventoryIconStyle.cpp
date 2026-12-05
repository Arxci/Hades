#include "Icons/InventoryIconStyle.h"

UInventoryIconStyle::UInventoryIconStyle()
{
	// A three-quarter view of a mesh modelled facing X: its front turned to the right, its top tipped toward the camera.
	DefaultRotation = FRotator(0.0, 120.0, 20.0);

	auto AddLight = [this](const FRotator& Direction, float Intensity, const FLinearColor& Color)
	{
		FInventoryIconLight& Light = Lights.AddDefaulted_GetRef();
		Light.Direction = Direction;
		Light.Intensity = Intensity;
		Light.Color = Color;
	};
	// Warm key from the upper left, cool fill from the right, rim from behind.
	AddLight(FRotator(-40.0, 35.0, 0.0), 2.5f, FLinearColor(1.0f, 0.95f, 0.9f));
	AddLight(FRotator(-10.0, -50.0, 0.0), 0.8f, FLinearColor(0.85f, 0.9f, 1.0f));
	AddLight(FRotator(-25.0, 160.0, 0.0), 1.5f, FLinearColor::White);
}

void UInventoryIconStyle::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	++ChangeCount;
}

void UInventoryIconStyle::PostEditUndo()
{
	Super::PostEditUndo();
	++ChangeCount;
}

bool UInventoryIconStyle::UsesSurface() const
{
	return Occlusion > 0.0f || Cavity > 0.0f || EdgeHighlight > 0.0f || Rim != 0.0f || Wear > 0.0f;
}

float UInventoryIconStyle::GetShadowReach() const
{
	if (!bDrawShadow)
	{
		return 0.0f;
	}
	const float Shift = static_cast<float>(FMath::Max(FMath::Abs(ShadowOffset.X), FMath::Abs(ShadowOffset.Y)));
	return ShadowSpread + ShadowSoftness + Shift;
}
