// Copyright Epic Games, Inc. All Rights Reserved.

#include "UIAnimThemeDataAsset.h"
#include "UIAnimSettings.h"
#include "UIAnimSubsystem.h"
#include "Components/Widget.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"

UUIAnimThemeDataAsset::UUIAnimThemeDataAsset()
{
	// Match built-in widget constructor defaults so a newly created Theme DataAsset is immediately usable
	DropdownAnimConfig.bIsHoverAnim = false;
	DropdownAnimConfig.AnimDuration = 0.25f;

	DropdownVisualConfig.HeaderFont = FCoreStyle::GetDefaultFontStyle("Regular", 12);
	DropdownVisualConfig.ArrowBrush.DrawAs = ESlateBrushDrawType::Image;
	DropdownVisualConfig.ArrowBrush.ImageSize = FVector2D(16.0, 16.0);
	DropdownVisualConfig.ArrowBrush.TintColor = FSlateColor(FLinearColor::White);

	static ConstructorHelpers::FObjectFinderOptional<UTexture2D> DefaultArrowFinder(TEXT("/ReactiveUIAnim/UI/Arrow.Arrow"));
	if (DefaultArrowFinder.Succeeded())
	{
		DropdownVisualConfig.ArrowBrush.SetResourceObject(DefaultArrowFinder.Get());
	}

	TransformVisualConfig.Transform.Default.Scale = FVector2D(1.0, 1.0);
	TransformVisualConfig.Transform.Animated.Scale = FVector2D(1.06, 1.06);

	TransitionBoxAnimConfig.bIsHoverAnim = false;
	TransitionBoxAnimConfig.AnimDuration = 0.3f;

	ModalAnimConfig.bIsHoverAnim = false;
	ModalAnimConfig.AnimDuration = 0.22f;
}

UUIAnimThemeDataAsset* UUIAnimThemeDataAsset::ResolveTheme(EUIAnimStyleSource StyleSource, UUIAnimThemeDataAsset* ThemePreset)
{
	switch (StyleSource)
	{
	case EUIAnimStyleSource::ThemePreset:
		return IsValid(ThemePreset) ? ThemePreset : nullptr;

	case EUIAnimStyleSource::ProjectTheme:
		if (const UReactiveUIAnimSettings* Settings = GetDefault<UReactiveUIAnimSettings>())
		{
			if (!Settings->DefaultTheme.IsNull())
			{
				return Settings->DefaultTheme.LoadSynchronous();
			}
		}
		return nullptr;

	case EUIAnimStyleSource::CustomLocal:
	default:
		return nullptr;
	}
}

void UUIAnimThemeDataAsset::BroadcastThemeRefreshToAllWidgets()
{
	for (TObjectIterator<UWidget> It; It; ++It)
	{
		UWidget* Widget = *It;
		if (!IsValid(Widget) || Widget->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
		{
			continue;
		}

		if (IUIAnimPlayableInterface* Playable = Cast<IUIAnimPlayableInterface>(Widget))
		{
			Playable->RefreshFromTheme();
		}
	}
}

#if WITH_EDITOR
void UUIAnimThemeDataAsset::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	BroadcastThemeRefreshToAllWidgets();
}
#endif
