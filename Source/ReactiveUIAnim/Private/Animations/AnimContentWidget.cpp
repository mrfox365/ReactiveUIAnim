// Copyright Epic Games, Inc. All Rights Reserved.

#include "Animations/AnimContentWidget.h"
#include "UIAnimSettings.h"
#include "UIAnimThemeDataAsset.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "UMG"

UAnimContentWidget::UAnimContentWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

TSharedRef<SWidget> UAnimContentWidget::RebuildWidget()
{
	TSharedRef<SWidget> OverlayWidget = Super::RebuildWidget();

	TintWrapperBorder = SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("NoBrush"))
		.Padding(0.0f)
		.ColorAndOpacity(VisualConfig.ContentColor.Default)
		[
			OverlayWidget
		];

	TintWrapperBorder->SetOnMouseEnter(FNoReplyPointerEventHandler::CreateUObject(this, &UAnimContentWidget::HandleSlateMouseEnter));
	TintWrapperBorder->SetOnMouseLeave(FSimpleNoReplyPointerEventHandler::CreateUObject(this, &UAnimContentWidget::HandleSlateMouseLeave));

	return TintWrapperBorder.ToSharedRef();
}

void UAnimContentWidget::SynchronizeProperties()
{
	ApplyThemeIfActive(false);
	AnimEngine.InitializeForOwner(*this);
	Super::SynchronizeProperties();

	if (!AnimEngine.bIsAnimPlaying)
	{
		AnimEngine.SnapToState(*this, EUIAnimDirection::Reverse);
	}
}

void UAnimContentWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	AnimEngine.CleanupOnDestroy(*this);
	TintWrapperBorder.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UAnimContentWidget::BeginDestroy()
{
	AnimEngine.CleanupOnDestroy(*this);
	Super::BeginDestroy();
}

void UAnimContentWidget::ApplyCoreAnim(float CurrentAlpha)
{
	if (TintWrapperBorder.IsValid())
	{
		TintWrapperBorder->SetColorAndOpacity(VisualConfig.ContentColor.GetCurrent());
	}
}

void UAnimContentWidget::InvalidateAnimPaint()
{
	if (TintWrapperBorder.IsValid())
	{
		TintWrapperBorder->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void UAnimContentWidget::HandleSlateMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (AnimBaseConfig.bIsHoverAnim && !IsDesignTime())
	{
		AnimEngine.HandleHoverEnter(*this);
	}
}

void UAnimContentWidget::HandleSlateMouseLeave(const FPointerEvent& InMouseEvent)
{
	if (AnimBaseConfig.bIsHoverAnim && !IsDesignTime())
	{
		AnimEngine.HandleHoverLeave(*this);
	}
}

void UAnimContentWidget::SetVisualConfig(const FAnimContentVisualConfig& NewVisualConfig, EUIAnimHotSwapTimePolicy HotSwapPolicy)
{
	const FLinearColor PrevCurrent = VisualConfig.ContentColor.Current;
	VisualConfig = NewVisualConfig;
	VisualConfig.ContentColor.Current = PrevCurrent;

	AnimEngine.RefreshOrHotSwap(*this, HotSwapPolicy);
}

UUIAnimThemeDataAsset* UAnimContentWidget::GetResolvedThemeAsset() const
{
	return UUIAnimThemeDataAsset::ResolveTheme(StyleSource, ThemePreset);
}

bool UAnimContentWidget::ApplyThemeIfActive(bool bPreserveLiveState)
{
	UUIAnimThemeDataAsset* Theme = GetResolvedThemeAsset();
	if (!IsValid(Theme))
	{
		return false;
	}

	const FLinearColor PrevCurrent = VisualConfig.ContentColor.Current;
	VisualConfig = Theme->ContentVisualConfig;
	AnimBaseConfig = Theme->ContentAnimConfig;

	if (bPreserveLiveState)
	{
		VisualConfig.ContentColor.Current = PrevCurrent;
	}
	return true;
}

void UAnimContentWidget::RefreshFromTheme()
{
	if (ApplyThemeIfActive(true))
	{
		AnimEngine.InitializeForOwner(*this);
		AnimEngine.RefreshOrHotSwap(*this);
	}
}

void UAnimContentWidget::CopyActiveThemeToLocal()
{
	if (ApplyThemeIfActive(false))
	{
		Modify();
		SynchronizeProperties();
	}
}

#if WITH_EDITOR
const FText UAnimContentWidget::GetPaletteCategory()
{
	return LOCTEXT("ReactiveUIPaletteCategory", "Reactive UI");
}

void UAnimContentWidget::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	for (TObjectIterator<UAnimContentWidget> It; It; ++It)
	{
		UAnimContentWidget* Instance = *It;
		if (!IsValid(Instance) || Instance->GetClass() != GetClass() || !Instance->IsDesignTime())
		{
			continue;
		}
		if (Instance != this && Instance->GetFName() != GetFName())
		{
			continue;
		}

		const FLinearColor PrevCurrent = Instance->VisualConfig.ContentColor.Current;
		Instance->StyleSource = StyleSource;
		Instance->ThemePreset = ThemePreset;
		Instance->VisualConfig = VisualConfig;
		Instance->AnimBaseConfig = AnimBaseConfig;
		Instance->ApplyThemeIfActive(false);
		Instance->VisualConfig.ContentColor.Current = PrevCurrent;

		Instance->AnimEngine.InitializeForOwner(*Instance);
		FUIAnimEngine::ApplyEditorPropertyChange(*Instance, PropertyChangedEvent);
	}
}
#endif

#undef LOCTEXT_NAMESPACE
