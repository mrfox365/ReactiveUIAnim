// Copyright Epic Games, Inc. All Rights Reserved.

#include "Widgets/AnimButtonWidget.h"
#include "MaterialSize/AnimMaterialSizeLibrary.h"
#include "UIAnimSettings.h"
#include "UIAnimThemeDataAsset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "UMG"

UAnimButtonWidget::UAnimButtonWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	TransparentButtonStyle.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
	TransparentButtonStyle.Hovered.DrawAs = ESlateBrushDrawType::NoDrawType;
	TransparentButtonStyle.Pressed.DrawAs = ESlateBrushDrawType::NoDrawType;
	TransparentButtonStyle.Disabled.DrawAs = ESlateBrushDrawType::NoDrawType;
	TransparentButtonStyle.NormalPadding = FMargin(0.0f);
	TransparentButtonStyle.PressedPadding = FMargin(0.0f);

	BackgroundBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	BackgroundBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;

	EffectBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
	DisabledBlend = FUIAnimFloat(0.0f, 0.0f);
}

TSharedRef<SWidget> UAnimButtonWidget::RebuildWidget()
{
	TSharedRef<SWidget> InnerContent = GetContent() ? GetContent()->TakeWidget() : SNullWidget::NullWidget;

	MyButton = SNew(SButton)
		.ButtonStyle(&TransparentButtonStyle)
		.ContentPadding(FMargin(0.0f))
		.OnClicked(FOnClicked::CreateUObject(this, &UAnimButtonWidget::HandleSlateClicked))
		.OnPressed(FSimpleDelegate::CreateUObject(this, &UAnimButtonWidget::HandleSlatePressed))
		.OnReleased(FSimpleDelegate::CreateUObject(this, &UAnimButtonWidget::HandleSlateReleased))
		.OnHovered(FSimpleDelegate::CreateUObject(this, &UAnimButtonWidget::HandleSlateHovered))
		.OnUnhovered(FSimpleDelegate::CreateUObject(this, &UAnimButtonWidget::HandleSlateUnhovered))
		[
			SNew(SOverlay)

			+ SOverlay::Slot()
			[
				SAssignNew(BackgroundBorder, SBorder)
				.BorderImage(&BackgroundBrush)
				.Padding(0.0f)
			]

			+ SOverlay::Slot()
			[
				SAssignNew(EffectImage, SImage)
				.Image(&EffectBrush)
				.Visibility(EVisibility::HitTestInvisible)
			]

			+ SOverlay::Slot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Fill)
			[
				SAssignNew(ContentTintBorder, SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("NoBrush"))
				.Padding(ButtonConfig.ContentPadding)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				[
					InnerContent
				]
			]
		];

	return MyButton.ToSharedRef();
}

void UAnimButtonWidget::OnSlotAdded(UPanelSlot* InSlot)
{
	if (ContentTintBorder.IsValid() && InSlot && InSlot->Content)
	{
		ContentTintBorder->SetContent(InSlot->Content->TakeWidget());
	}
}

void UAnimButtonWidget::OnSlotRemoved(UPanelSlot* InSlot)
{
	if (ContentTintBorder.IsValid())
	{
		ContentTintBorder->SetContent(SNullWidget::NullWidget);
	}
}

void UAnimButtonWidget::SyncStaticBrushesAndEffect()
{
	const FUIAnimBorderVisualConfig& Bg = ButtonConfig.Background;
	BackgroundBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	BackgroundBrush.OutlineSettings.CornerRadii = Bg.CornerRadii;
	BackgroundBrush.OutlineSettings.Width = Bg.OutlineThickness;
	BackgroundBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	BackgroundBrush.OutlineSettings.bUseBrushTransparency = Bg.bUseBrushTransparency;

	if (ContentTintBorder.IsValid())
	{
		ContentTintBorder->SetPadding(ButtonConfig.ContentPadding);
	}

	const FAnimMaterialEffectConfig& Eff = ButtonConfig.Effect;
	if (IsValid(Eff.EffectMaterial))
	{
		if (LastEffectMaterial != Eff.EffectMaterial || !IsValid(CachedEffectMID))
		{
			CachedEffectMID = UMaterialInstanceDynamic::Create(Eff.EffectMaterial, this);
			LastEffectMaterial = Eff.EffectMaterial;
		}

		EffectBrush.DrawAs = ESlateBrushDrawType::Image;
		EffectBrush.SetResourceObject(CachedEffectMID);

		if (EffectImage.IsValid())
		{
			EffectImage->SetImage(&EffectBrush);
			EffectImage->SetVisibility(EVisibility::HitTestInvisible);
		}

		if (Eff.bAutoUpdateMaterialSize && IsValid(CachedEffectMID))
		{
			UAnimMaterialSizeLibrary::SetupWidgetMaterialSizeWithMID(
				this,
				CachedEffectMID,
				Eff.WidthParameterName,
				Eff.HeightParameterName
			);
		}
		else
		{
			UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);
		}
	}
	else
	{
		CachedEffectMID = nullptr;
		LastEffectMaterial = nullptr;
		EffectBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
		EffectBrush.SetResourceObject(nullptr);
		UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);

		if (EffectImage.IsValid())
		{
			EffectImage->SetVisibility(EVisibility::Collapsed);
		}
	}
}

void UAnimButtonWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	ApplyThemeIfActive(false);
	SyncStaticBrushesAndEffect();
	AnimEngine.InitializeForOwner(*this);

	const float DisabledTarget = bButtonDisabled ? 1.0f : 0.0f;
	DisabledBlend.Default = DisabledTarget;
	DisabledBlend.Animated = DisabledTarget;

	if (!AnimEngine.bIsAnimPlaying)
	{
		AnimEngine.SnapToState(*this, EUIAnimDirection::Reverse);
	}
}

void UAnimButtonWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	AnimEngine.CleanupOnDestroy(*this);
	UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);
	MyButton.Reset();
	BackgroundBorder.Reset();
	EffectImage.Reset();
	ContentTintBorder.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UAnimButtonWidget::BeginDestroy()
{
	AnimEngine.CleanupOnDestroy(*this);
	UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);
	Super::BeginDestroy();
}

void UAnimButtonWidget::SetButtonDisabled(bool bNewDisabled, bool bInstant)
{
	if (bButtonDisabled == bNewDisabled && !bInstant)
	{
		return;
	}

	bButtonDisabled = bNewDisabled;
	if (bButtonDisabled)
	{
		AnimEngine.ReleaseHoverOcclusion(*this);
	}
	const float TargetBlend = bButtonDisabled ? 1.0f : 0.0f;

	DisabledBlend.Default = TargetBlend;
	DisabledBlend.Animated = TargetBlend;

	if (bInstant)
	{
		DisabledBlend.Current = TargetBlend;
		AnimEngine.SnapToState(*this, EUIAnimDirection::Reverse);
		return;
	}

	// Smoothly animate transition into/out of Disabled state from the exact current colors
	if (AnimEngine.bIsAnimPlaying)
	{
		AnimEngine.HotSwap(*this, EUIAnimHotSwapTimePolicy::FullDuration);
	}
	else
	{
		AnimEngine.Play(*this, EUIAnimDirection::Reverse, false, false);
		// Ensure playback runs even if LogicalTimelinePos was already at 0.0
		if (!AnimEngine.bIsAnimPlaying)
		{
			AnimEngine.LogicalTimelinePos = 1.0f;
			AnimEngine.Play(*this, EUIAnimDirection::Reverse, false, false);
		}
	}
}

void UAnimButtonWidget::ApplyCoreAnim(float CurrentAlpha)
{
	const float D = FMath::Clamp(DisabledBlend.GetCurrent(), 0.0f, 1.0f);

	const FLinearColor FinalBg = FMath::Lerp(ButtonConfig.Background.BorderColor.GetCurrent(), ButtonConfig.DisabledBackgroundColor, D);
	const FLinearColor FinalOut = FMath::Lerp(ButtonConfig.Background.OutlineColor.GetCurrent(), ButtonConfig.DisabledOutlineColor, D);
	const FLinearColor FinalContent = FMath::Lerp(ButtonConfig.Content.ContentColor.GetCurrent(), ButtonConfig.DisabledContentColor, D);

	BackgroundBrush.TintColor = FSlateColor(FinalBg);
	BackgroundBrush.OutlineSettings.Color = FSlateColor(FinalOut);

	if (BackgroundBorder.IsValid())
	{
		BackgroundBorder->SetBorderImage(&BackgroundBrush);
	}

	if (ContentTintBorder.IsValid())
	{
		ContentTintBorder->SetColorAndOpacity(FinalContent);
	}

	if (IsValid(CachedEffectMID) && !ButtonConfig.Effect.AnimParameterName.IsNone())
	{
		CachedEffectMID->SetScalarParameterValue(ButtonConfig.Effect.AnimParameterName, ButtonConfig.Effect.AnimValue.GetCurrent() * (1.0f - D));
	}

	const float Scale = FMath::Lerp(ButtonConfig.HoverScale.GetCurrent(), 1.0f, D);
	if (!FMath::IsNearlyEqual(Scale, 1.0f) || !GetRenderTransform().Scale.Equals(FVector2D(1.0, 1.0)))
	{
		SetRenderScale(FVector2D(Scale, Scale));
	}
}

void UAnimButtonWidget::InvalidateAnimPaint()
{
	if (MyButton.IsValid())
	{
		MyButton->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

FReply UAnimButtonWidget::HandleSlateClicked()
{
	if (bButtonDisabled)
	{
		return FReply::Handled();
	}
	OnClicked.Broadcast();
	return FReply::Handled();
}

void UAnimButtonWidget::HandleSlatePressed()
{
	if (!bButtonDisabled)
	{
		OnPressed.Broadcast();
	}
}

void UAnimButtonWidget::HandleSlateReleased()
{
	if (!bButtonDisabled)
	{
		OnReleased.Broadcast();
	}
}

void UAnimButtonWidget::HandleSlateHovered()
{
	if (bButtonDisabled)
	{
		return;
	}
	if (AnimBaseConfig.bIsHoverAnim && !IsDesignTime())
	{
		AnimEngine.HandleHoverEnter(*this);
	}
	OnHovered.Broadcast();
}

void UAnimButtonWidget::HandleSlateUnhovered()
{
	if (bButtonDisabled)
	{
		AnimEngine.ReleaseHoverOcclusion(*this);
		return;
	}
	if (AnimBaseConfig.bIsHoverAnim && !IsDesignTime())
	{
		AnimEngine.HandleHoverLeave(*this);
	}
	OnUnhovered.Broadcast();
}

void UAnimButtonWidget::SetButtonConfig(const FAnimButtonVisualConfig& NewButtonConfig, EUIAnimHotSwapTimePolicy HotSwapPolicy)
{
	const FLinearColor PrevBg = ButtonConfig.Background.BorderColor.Current;
	const FLinearColor PrevOut = ButtonConfig.Background.OutlineColor.Current;
	const FLinearColor PrevContent = ButtonConfig.Content.ContentColor.Current;
	const float PrevEff = ButtonConfig.Effect.AnimValue.Current;
	const float PrevScale = ButtonConfig.HoverScale.Current;

	ButtonConfig = NewButtonConfig;
	ButtonConfig.Background.BorderColor.Current = PrevBg;
	ButtonConfig.Background.OutlineColor.Current = PrevOut;
	ButtonConfig.Content.ContentColor.Current = PrevContent;
	ButtonConfig.Effect.AnimValue.Current = PrevEff;
	ButtonConfig.HoverScale.Current = PrevScale;

	SyncStaticBrushesAndEffect();
	AnimEngine.RefreshOrHotSwap(*this, HotSwapPolicy);
}

UUIAnimThemeDataAsset* UAnimButtonWidget::GetResolvedThemeAsset() const
{
	return UUIAnimThemeDataAsset::ResolveTheme(StyleSource, ThemePreset);
}

bool UAnimButtonWidget::ApplyThemeIfActive(bool bPreserveLiveState)
{
	UUIAnimThemeDataAsset* Theme = GetResolvedThemeAsset();
	if (!IsValid(Theme))
	{
		return false;
	}

	const FLinearColor PrevBg = ButtonConfig.Background.BorderColor.Current;
	const FLinearColor PrevOut = ButtonConfig.Background.OutlineColor.Current;
	const FLinearColor PrevContent = ButtonConfig.Content.ContentColor.Current;
	const float PrevEff = ButtonConfig.Effect.AnimValue.Current;
	const float PrevScale = ButtonConfig.HoverScale.Current;

	ButtonConfig = Theme->ButtonVisualConfig;
	AnimBaseConfig = Theme->ButtonAnimConfig;

	if (bPreserveLiveState)
	{
		ButtonConfig.Background.BorderColor.Current = PrevBg;
		ButtonConfig.Background.OutlineColor.Current = PrevOut;
		ButtonConfig.Content.ContentColor.Current = PrevContent;
		ButtonConfig.Effect.AnimValue.Current = PrevEff;
		ButtonConfig.HoverScale.Current = PrevScale;
	}
	return true;
}

void UAnimButtonWidget::RefreshFromTheme()
{
	if (ApplyThemeIfActive(true))
	{
		SyncStaticBrushesAndEffect();
		AnimEngine.InitializeForOwner(*this);
		AnimEngine.RefreshOrHotSwap(*this);
	}
}

void UAnimButtonWidget::CopyActiveThemeToLocal()
{
	if (ApplyThemeIfActive(false))
	{
		Modify();
		SynchronizeProperties();
	}
}

#if WITH_EDITOR
const FText UAnimButtonWidget::GetPaletteCategory()
{
	return LOCTEXT("ReactiveUIPaletteCategory", "Reactive UI");
}

void UAnimButtonWidget::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	for (TObjectIterator<UAnimButtonWidget> It; It; ++It)
	{
		UAnimButtonWidget* Instance = *It;
		if (!IsValid(Instance) || Instance->GetClass() != GetClass() || !Instance->IsDesignTime())
		{
			continue;
		}
		if (Instance != this && Instance->GetFName() != GetFName())
		{
			continue;
		}

		const FLinearColor PrevBg = Instance->ButtonConfig.Background.BorderColor.Current;
		const FLinearColor PrevOut = Instance->ButtonConfig.Background.OutlineColor.Current;
		const FLinearColor PrevContent = Instance->ButtonConfig.Content.ContentColor.Current;
		const float PrevEff = Instance->ButtonConfig.Effect.AnimValue.Current;
		const float PrevScale = Instance->ButtonConfig.HoverScale.Current;

		Instance->StyleSource = StyleSource;
		Instance->ThemePreset = ThemePreset;
		Instance->ButtonConfig = ButtonConfig;
		Instance->AnimBaseConfig = AnimBaseConfig;
		Instance->bButtonDisabled = bButtonDisabled;
		Instance->ApplyThemeIfActive(false);

		Instance->ButtonConfig.Background.BorderColor.Current = PrevBg;
		Instance->ButtonConfig.Background.OutlineColor.Current = PrevOut;
		Instance->ButtonConfig.Content.ContentColor.Current = PrevContent;
		Instance->ButtonConfig.Effect.AnimValue.Current = PrevEff;
		Instance->ButtonConfig.HoverScale.Current = PrevScale;

		const float DisabledTarget = bButtonDisabled ? 1.0f : 0.0f;
		Instance->DisabledBlend.Default = DisabledTarget;
		Instance->DisabledBlend.Animated = DisabledTarget;
		Instance->DisabledBlend.Current = DisabledTarget;

		Instance->SyncStaticBrushesAndEffect();
		Instance->AnimEngine.InitializeForOwner(*Instance);
		FUIAnimEngine::ApplyEditorPropertyChange(*Instance, PropertyChangedEvent);
	}
}
#endif

#undef LOCTEXT_NAMESPACE
