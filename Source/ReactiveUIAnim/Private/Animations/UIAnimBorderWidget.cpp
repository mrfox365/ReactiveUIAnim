// Copyright Epic Games, Inc. All Rights Reserved.

#include "Animations/UIAnimBorderWidget.h"
#include "UIAnimSettings.h"
#include "UIAnimThemeDataAsset.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Layout/SBorder.h"

#define LOCTEXT_NAMESPACE "UMG"

UUIAnimBorderWidget::UUIAnimBorderWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Background.DrawAs = ESlateBrushDrawType::RoundedBox;
	Background.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
}

TSharedRef<SWidget> UUIAnimBorderWidget::RebuildWidget()
{
	TSharedRef<SWidget> Widget = Super::RebuildWidget();
	if (MyBorder.IsValid())
	{
		MyBorder->SetOnMouseEnter(FNoReplyPointerEventHandler::CreateUObject(this, &UUIAnimBorderWidget::HandleSlateMouseEnter));
		MyBorder->SetOnMouseLeave(FSimpleNoReplyPointerEventHandler::CreateUObject(this, &UUIAnimBorderWidget::HandleSlateMouseLeave));
	}
	return Widget;
}

void UUIAnimBorderWidget::SynchronizeProperties()
{
	ApplyThemeIfActive(false);
	SyncStaticBrushSettings();
	AnimEngine.InitializeForOwner(*this);
	Super::SynchronizeProperties();

	if (MyBorder.IsValid())
	{
		MyBorder->SetOnMouseEnter(FNoReplyPointerEventHandler::CreateUObject(this, &UUIAnimBorderWidget::HandleSlateMouseEnter));
		MyBorder->SetOnMouseLeave(FSimpleNoReplyPointerEventHandler::CreateUObject(this, &UUIAnimBorderWidget::HandleSlateMouseLeave));
	}

	if (!AnimEngine.bIsAnimPlaying)
	{
		AnimEngine.SnapToState(*this, EUIAnimDirection::Reverse);
	}
}

void UUIAnimBorderWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	AnimEngine.CleanupOnDestroy(*this);
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UUIAnimBorderWidget::BeginDestroy()
{
	AnimEngine.CleanupOnDestroy(*this);
	Super::BeginDestroy();
}

void UUIAnimBorderWidget::SyncStaticBrushSettings()
{
	Background.DrawAs = ESlateBrushDrawType::RoundedBox;
	Background.OutlineSettings.CornerRadii = VisualConfig.CornerRadii;
	Background.OutlineSettings.Width = VisualConfig.OutlineThickness;
	Background.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	Background.OutlineSettings.bUseBrushTransparency = VisualConfig.bUseBrushTransparency;
}

void UUIAnimBorderWidget::ApplyCoreAnim(float CurrentAlpha)
{
	Background.TintColor = FSlateColor(VisualConfig.BorderColor.GetCurrent());
	Background.OutlineSettings.Color = FSlateColor(VisualConfig.OutlineColor.GetCurrent());

	if (MyBorder.IsValid())
	{
		MyBorder->SetBorderImage(&Background);
	}
}

void UUIAnimBorderWidget::InvalidateAnimPaint()
{
	if (MyBorder.IsValid())
	{
		MyBorder->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void UUIAnimBorderWidget::HandleSlateMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (AnimBaseConfig.bIsHoverAnim && !IsDesignTime())
	{
		AnimEngine.HandleHoverEnter(*this);
	}
}

void UUIAnimBorderWidget::HandleSlateMouseLeave(const FPointerEvent& InMouseEvent)
{
	if (AnimBaseConfig.bIsHoverAnim && !IsDesignTime())
	{
		AnimEngine.HandleHoverLeave(*this);
	}
}

void UUIAnimBorderWidget::SetVisualConfig(const FUIAnimBorderVisualConfig& NewVisualConfig, EUIAnimHotSwapTimePolicy HotSwapPolicy)
{
	const FLinearColor PrevBorder = VisualConfig.BorderColor.Current;
	const FLinearColor PrevOutline = VisualConfig.OutlineColor.Current;

	VisualConfig = NewVisualConfig;
	VisualConfig.BorderColor.Current = PrevBorder;
	VisualConfig.OutlineColor.Current = PrevOutline;

	SyncStaticBrushSettings();
	AnimEngine.RefreshOrHotSwap(*this, HotSwapPolicy);
}

UUIAnimThemeDataAsset* UUIAnimBorderWidget::GetResolvedThemeAsset() const
{
	return UUIAnimThemeDataAsset::ResolveTheme(StyleSource, ThemePreset);
}

bool UUIAnimBorderWidget::ApplyThemeIfActive(bool bPreserveLiveState)
{
	UUIAnimThemeDataAsset* Theme = GetResolvedThemeAsset();
	if (!IsValid(Theme))
	{
		return false;
	}

	const FLinearColor PrevBorder = VisualConfig.BorderColor.Current;
	const FLinearColor PrevOutline = VisualConfig.OutlineColor.Current;

	VisualConfig = Theme->BorderVisualConfig;
	AnimBaseConfig = Theme->BorderAnimConfig;

	if (bPreserveLiveState)
	{
		VisualConfig.BorderColor.Current = PrevBorder;
		VisualConfig.OutlineColor.Current = PrevOutline;
	}
	return true;
}

void UUIAnimBorderWidget::RefreshFromTheme()
{
	if (ApplyThemeIfActive(true))
	{
		SyncStaticBrushSettings();
		AnimEngine.InitializeForOwner(*this);
		AnimEngine.RefreshOrHotSwap(*this);
	}
}

void UUIAnimBorderWidget::CopyActiveThemeToLocal()
{
	if (ApplyThemeIfActive(false))
	{
		Modify();
		SynchronizeProperties();
	}
}

#if WITH_EDITOR
const FText UUIAnimBorderWidget::GetPaletteCategory()
{
	return LOCTEXT("ReactiveUIPaletteCategory", "Reactive UI");
}

void UUIAnimBorderWidget::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	for (TObjectIterator<UUIAnimBorderWidget> It; It; ++It)
	{
		UUIAnimBorderWidget* Instance = *It;
		if (!IsValid(Instance) || Instance->GetClass() != GetClass() || !Instance->IsDesignTime())
		{
			continue;
		}
		if (Instance != this && Instance->GetFName() != GetFName())
		{
			continue;
		}

		const FLinearColor PrevBorderCurrent = Instance->VisualConfig.BorderColor.Current;
		const FLinearColor PrevOutlineCurrent = Instance->VisualConfig.OutlineColor.Current;

		Instance->StyleSource = StyleSource;
		Instance->ThemePreset = ThemePreset;
		Instance->VisualConfig = VisualConfig;
		Instance->AnimBaseConfig = AnimBaseConfig;
		Instance->ApplyThemeIfActive(false);

		Instance->VisualConfig.BorderColor.Current = PrevBorderCurrent;
		Instance->VisualConfig.OutlineColor.Current = PrevOutlineCurrent;

		Instance->SyncStaticBrushSettings();
		Instance->AnimEngine.InitializeForOwner(*Instance);
		FUIAnimEngine::ApplyEditorPropertyChange(*Instance, PropertyChangedEvent);
	}
}
#endif

#undef LOCTEXT_NAMESPACE
