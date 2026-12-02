// Copyright Epic Games, Inc. All Rights Reserved.

#include "Animations/AnimTransformWidget.h"
#include "UIAnimSettings.h"
#include "UIAnimThemeDataAsset.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Layout/SBorder.h"

#define LOCTEXT_NAMESPACE "UMG"

UAnimTransformWidget::UAnimTransformWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	VisualConfig.Transform.Default.Scale = FVector2D(1.0, 1.0);
	VisualConfig.Transform.Animated.Scale = FVector2D(1.06, 1.06);
}

TSharedRef<SWidget> UAnimTransformWidget::RebuildWidget()
{
	TSharedRef<SWidget> OverlayWidget = Super::RebuildWidget();

	HoverWrapperBorder = SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("NoBrush"))
		.Padding(0.0f)
		[
			OverlayWidget
		];

	HoverWrapperBorder->SetOnMouseEnter(FNoReplyPointerEventHandler::CreateUObject(this, &UAnimTransformWidget::HandleSlateMouseEnter));
	HoverWrapperBorder->SetOnMouseLeave(FSimpleNoReplyPointerEventHandler::CreateUObject(this, &UAnimTransformWidget::HandleSlateMouseLeave));

	return HoverWrapperBorder.ToSharedRef();
}

void UAnimTransformWidget::SynchronizeProperties()
{
	ApplyThemeIfActive(false);
	AnimEngine.InitializeForOwner(*this);
	Super::SynchronizeProperties();

	if (!AnimEngine.bIsAnimPlaying)
	{
		AnimEngine.SnapToState(*this, EUIAnimDirection::Reverse);
	}
}

void UAnimTransformWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	AnimEngine.CleanupOnDestroy(*this);
	HoverWrapperBorder.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UAnimTransformWidget::BeginDestroy()
{
	AnimEngine.CleanupOnDestroy(*this);
	Super::BeginDestroy();
}

void UAnimTransformWidget::ApplyCoreAnim(float CurrentAlpha)
{
	SetRenderTransform(VisualConfig.Transform.GetCurrent());
	SetRenderOpacity(VisualConfig.Opacity.GetCurrent());
}

void UAnimTransformWidget::InvalidateAnimPaint()
{
	if (HoverWrapperBorder.IsValid())
	{
		HoverWrapperBorder->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void UAnimTransformWidget::HandleSlateMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (AnimBaseConfig.bIsHoverAnim && !IsDesignTime())
	{
		AnimEngine.HandleHoverEnter(*this);
	}
}

void UAnimTransformWidget::HandleSlateMouseLeave(const FPointerEvent& InMouseEvent)
{
	if (AnimBaseConfig.bIsHoverAnim && !IsDesignTime())
	{
		AnimEngine.HandleHoverLeave(*this);
	}
}

void UAnimTransformWidget::SetVisualConfig(const FAnimTransformVisualConfig& NewVisualConfig, EUIAnimHotSwapTimePolicy HotSwapPolicy)
{
	const FWidgetTransform PrevTransform = VisualConfig.Transform.Current;
	const float PrevOpacity = VisualConfig.Opacity.Current;

	VisualConfig = NewVisualConfig;
	VisualConfig.Transform.Current = PrevTransform;
	VisualConfig.Opacity.Current = PrevOpacity;

	AnimEngine.RefreshOrHotSwap(*this, HotSwapPolicy);
}

UUIAnimThemeDataAsset* UAnimTransformWidget::GetResolvedThemeAsset() const
{
	return UUIAnimThemeDataAsset::ResolveTheme(StyleSource, ThemePreset);
}

bool UAnimTransformWidget::ApplyThemeIfActive(bool bPreserveLiveState)
{
	UUIAnimThemeDataAsset* Theme = GetResolvedThemeAsset();
	if (!IsValid(Theme))
	{
		return false;
	}

	const FWidgetTransform PrevTransform = VisualConfig.Transform.Current;
	const float PrevOpacity = VisualConfig.Opacity.Current;

	VisualConfig = Theme->TransformVisualConfig;
	AnimBaseConfig = Theme->TransformAnimConfig;

	if (bPreserveLiveState)
	{
		VisualConfig.Transform.Current = PrevTransform;
		VisualConfig.Opacity.Current = PrevOpacity;
	}
	return true;
}

void UAnimTransformWidget::RefreshFromTheme()
{
	if (ApplyThemeIfActive(true))
	{
		AnimEngine.InitializeForOwner(*this);
		AnimEngine.RefreshOrHotSwap(*this);
	}
}

void UAnimTransformWidget::CopyActiveThemeToLocal()
{
	if (ApplyThemeIfActive(false))
	{
		Modify();
		SynchronizeProperties();
	}
}

#if WITH_EDITOR
const FText UAnimTransformWidget::GetPaletteCategory()
{
	return LOCTEXT("ReactiveUIPaletteCategory", "Reactive UI");
}

void UAnimTransformWidget::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	for (TObjectIterator<UAnimTransformWidget> It; It; ++It)
	{
		UAnimTransformWidget* Instance = *It;
		if (!IsValid(Instance) || Instance->GetClass() != GetClass() || !Instance->IsDesignTime())
		{
			continue;
		}
		if (Instance != this && Instance->GetFName() != GetFName())
		{
			continue;
		}

		const FWidgetTransform PrevTransform = Instance->VisualConfig.Transform.Current;
		const float PrevOpacity = Instance->VisualConfig.Opacity.Current;

		Instance->StyleSource = StyleSource;
		Instance->ThemePreset = ThemePreset;
		Instance->VisualConfig = VisualConfig;
		Instance->AnimBaseConfig = AnimBaseConfig;
		Instance->ApplyThemeIfActive(false);
		Instance->VisualConfig.Transform.Current = PrevTransform;
		Instance->VisualConfig.Opacity.Current = PrevOpacity;

		Instance->AnimEngine.InitializeForOwner(*Instance);
		FUIAnimEngine::ApplyEditorPropertyChange(*Instance, PropertyChangedEvent);
	}
}
#endif

#undef LOCTEXT_NAMESPACE
