// Copyright Epic Games, Inc. All Rights Reserved.

#include "Widgets/AnimDropdownWidget.h"
#include "UIAnimSettings.h"
#include "UIAnimThemeDataAsset.h"
#include "Engine/Texture2D.h"
#include "Math/TransformCalculus2D.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "UMG"

UAnimDropdownWidget::UAnimDropdownWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AnimBaseConfig.bIsHoverAnim = false;
	AnimBaseConfig.AnimDuration = 0.25f;

	DropdownConfig.HeaderFont = FCoreStyle::GetDefaultFontStyle("Regular", 12);

	DropdownConfig.ArrowBrush.DrawAs = ESlateBrushDrawType::Image;
	DropdownConfig.ArrowBrush.ImageSize = FVector2D(16.0, 16.0);
	DropdownConfig.ArrowBrush.TintColor = FSlateColor(FLinearColor::White);

	static ConstructorHelpers::FObjectFinderOptional<UTexture2D> DefaultArrowFinder(TEXT("/ReactiveUIAnim/UI/Arrow.Arrow"));
	if (DefaultArrowFinder.Succeeded())
	{
		DropdownConfig.ArrowBrush.SetResourceObject(DefaultArrowFinder.Get());
	}

	TransparentButtonStyle.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
	TransparentButtonStyle.Hovered.DrawAs = ESlateBrushDrawType::NoDrawType;
	TransparentButtonStyle.Pressed.DrawAs = ESlateBrushDrawType::NoDrawType;
	TransparentButtonStyle.Disabled.DrawAs = ESlateBrushDrawType::NoDrawType;
	TransparentButtonStyle.NormalPadding = FMargin(0.0f);
	TransparentButtonStyle.PressedPadding = FMargin(0.0f);

	HeaderBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	HeaderBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;

	BodyBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	BodyBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	BodyBrush.OutlineSettings.CornerRadii = FVector4(8.0f, 8.0f, 8.0f, 8.0f);
}

TSharedRef<SWidget> UAnimDropdownWidget::RebuildWidget()
{
	TSharedRef<SWidget> InnerContent = GetContent() ? GetContent()->TakeWidget() : SNullWidget::NullWidget;

	return SNew(SVerticalBox)

		// Clickable Header Bar
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SAssignNew(HeaderButton, SButton)
			.ButtonStyle(&TransparentButtonStyle)
			.ContentPadding(FMargin(0.0f))
			.OnClicked(FOnClicked::CreateUObject(this, &UAnimDropdownWidget::HandleHeaderClicked))
			[
				SAssignNew(HeaderBorder, SBorder)
				.BorderImage(&HeaderBrush)
				.Padding(DropdownConfig.HeaderPadding)
				[
					SNew(SHorizontalBox)

					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					.VAlign(VAlign_Center)
					[
						SAssignNew(HeaderTextBlock, STextBlock)
						.Text(DropdownConfig.HeaderText)
						.Font(DropdownConfig.HeaderFont)
						.ColorAndOpacity(DropdownConfig.HeaderTextColor.Default)
						.ShadowOffset(DropdownConfig.HeaderTextShadowOffset)
						.ShadowColorAndOpacity(DropdownConfig.HeaderTextShadowColor)
						.Justification(DropdownConfig.HeaderTextJustification)
						.TransformPolicy(DropdownConfig.HeaderTextTransformPolicy)
						.AutoWrapText(DropdownConfig.bAutoWrapHeaderText)
					]

					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(DropdownConfig.ArrowPadding)
					[
						SAssignNew(ArrowPivotBox, SBox)
						.RenderTransformPivot(FVector2D(0.5, 0.5))
						[
							SAssignNew(ArrowImage, SImage)
							.Image(&DropdownConfig.ArrowBrush)
							.ColorAndOpacity(DropdownConfig.bTintArrowWithHeaderColor
								? FSlateColor(DropdownConfig.HeaderTextColor.Default)
								: DropdownConfig.ArrowBrush.TintColor)
						]
					]
				]
			]
		]

		// Animated Gap between Header and Body
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SAssignNew(HeaderBodySpacerBox, SBox)
			.HeightOverride(0.0f)
		]

		// Collapsible Content Body
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SAssignNew(CollapsibleHeightBox, SBox)
			.Clipping(EWidgetClipping::ClipToBounds)
			[
				SAssignNew(BodyContentBorder, SBorder)
				.BorderImage(&BodyBrush)
				.Padding(DropdownConfig.BodyPadding)
				[
					InnerContent
				]
			]
		];
}

void UAnimDropdownWidget::OnSlotAdded(UPanelSlot* InSlot)
{
	if (BodyContentBorder.IsValid() && InSlot && InSlot->Content)
	{
		BodyContentBorder->SetContent(InSlot->Content->TakeWidget());
	}
	SynchronizeProperties();
}

void UAnimDropdownWidget::OnSlotRemoved(UPanelSlot* InSlot)
{
	if (BodyContentBorder.IsValid())
	{
		BodyContentBorder->SetContent(SNullWidget::NullWidget);
	}
	SynchronizeProperties();
}

void UAnimDropdownWidget::SyncStaticStyles()
{
	const FUIAnimBorderVisualConfig& HS = DropdownConfig.HeaderStyle;
	HeaderBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	HeaderBrush.OutlineSettings.CornerRadii = HS.CornerRadii;
	HeaderBrush.OutlineSettings.Width = HS.OutlineThickness;
	HeaderBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	HeaderBrush.OutlineSettings.bUseBrushTransparency = HS.bUseBrushTransparency;

	BodyBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	BodyBrush.OutlineSettings.CornerRadii = DropdownConfig.BodyCornerRadii;
	BodyBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	BodyBrush.TintColor = FSlateColor(DropdownConfig.BodyBackgroundColor);

	if (HeaderBorder.IsValid())
	{
		HeaderBorder->SetPadding(DropdownConfig.HeaderPadding);
	}
	if (HeaderTextBlock.IsValid())
	{
		HeaderTextBlock->SetText(DropdownConfig.HeaderText);
		HeaderTextBlock->SetFont(DropdownConfig.HeaderFont);
		HeaderTextBlock->SetShadowOffset(DropdownConfig.HeaderTextShadowOffset);
		HeaderTextBlock->SetShadowColorAndOpacity(DropdownConfig.HeaderTextShadowColor);
		HeaderTextBlock->SetJustification(DropdownConfig.HeaderTextJustification);
		HeaderTextBlock->SetTransformPolicy(DropdownConfig.HeaderTextTransformPolicy);
		HeaderTextBlock->SetAutoWrapText(DropdownConfig.bAutoWrapHeaderText);
	}
	if (ArrowImage.IsValid())
	{
		ArrowImage->SetImage(&DropdownConfig.ArrowBrush);
	}
	if (BodyContentBorder.IsValid())
	{
		BodyContentBorder->SetPadding(DropdownConfig.BodyPadding);
		BodyContentBorder->SetBorderImage(&BodyBrush);
	}
}

float UAnimDropdownWidget::MeasureExpandedHeight()
{
	if (GetContent() == nullptr)
	{
		return 0.0f;
	}

	if (DropdownConfig.ExplicitExpandedHeight > KINDA_SMALL_NUMBER)
	{
		return DropdownConfig.ExplicitExpandedHeight;
	}

	if (BodyContentBorder.IsValid())
	{
		BodyContentBorder->SlatePrepass(1.0f);
		const float DesiredH = static_cast<float>(BodyContentBorder->GetDesiredSize().Y);
		if (DesiredH > 1.0f)
		{
			return DesiredH;
		}
	}

	return 120.0f;
}

void UAnimDropdownWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	ApplyThemeIfActive(false);
	SyncStaticStyles();
	AnimEngine.InitializeForOwner(*this);

	const bool bDisabled = IsEffectivelyDisabled();
	const float DisabledTarget = bDisabled ? 1.0f : 0.0f;

	DisabledBlend.Default = DisabledTarget;
	DisabledBlend.Animated = DisabledTarget;

	AnimatedHeight.Default = 0.0f;
	AnimatedHeight.Animated = bDisabled ? 0.0f : MeasureExpandedHeight();
	AnimatedSpacing.Default = 0.0f;
	AnimatedSpacing.Animated = bDisabled ? 0.0f : DropdownConfig.HeaderBodySpacing;
	ArrowRotation.Default = DropdownConfig.ArrowClosedAngle;
	ArrowRotation.Animated = DropdownConfig.ArrowOpenAngle;

	if (!AnimEngine.bIsAnimPlaying)
	{
		const bool bInitialOpen = !bDisabled && (IsDesignTime() ? DropdownConfig.bDesignTimeOpen : DropdownConfig.bStartOpen);
		bIsOpen = bInitialOpen;
		DisabledBlend.Current = DisabledTarget;
		AnimEngine.SnapToState(*this, bInitialOpen ? EUIAnimDirection::Forward : EUIAnimDirection::Reverse);
	}
}

void UAnimDropdownWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	AnimEngine.CleanupOnDestroy(*this);
	HeaderButton.Reset();
	HeaderBorder.Reset();
	HeaderTextBlock.Reset();
	ArrowPivotBox.Reset();
	ArrowImage.Reset();
	HeaderBodySpacerBox.Reset();
	CollapsibleHeightBox.Reset();
	BodyContentBorder.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UAnimDropdownWidget::BeginDestroy()
{
	AnimEngine.CleanupOnDestroy(*this);
	Super::BeginDestroy();
}

void UAnimDropdownWidget::SetOpen(bool bNewOpen, bool bInstant)
{
	if (IsEffectivelyDisabled() && bNewOpen)
	{
		return;
	}

	if (bIsOpen == bNewOpen && !bInstant)
	{
		return;
	}

	bIsOpen = bNewOpen;
	AnimatedHeight.Animated = MeasureExpandedHeight();
	AnimatedSpacing.Animated = (GetContent() != nullptr) ? DropdownConfig.HeaderBodySpacing : 0.0f;
	ArrowRotation.Default = DropdownConfig.ArrowClosedAngle;
	ArrowRotation.Animated = DropdownConfig.ArrowOpenAngle;

	const EUIAnimDirection Dir = bIsOpen ? EUIAnimDirection::Forward : EUIAnimDirection::Reverse;
	if (bInstant)
	{
		AnimEngine.SnapToState(*this, Dir);
	}
	else
	{
		AnimEngine.Play(*this, Dir, false, false);
	}

	OnStateChanged.Broadcast(bIsOpen);
}

void UAnimDropdownWidget::Toggle()
{
	if (!IsEffectivelyDisabled())
	{
		SetOpen(!bIsOpen, false);
	}
}

void UAnimDropdownWidget::SetDropdownDisabled(bool bNewDisabled, bool bInstant)
{
	bManuallyDisabled = bNewDisabled;
	const bool bEffectiveDisabled = IsEffectivelyDisabled();
	const float TargetBlend = bEffectiveDisabled ? 1.0f : 0.0f;

	DisabledBlend.Default = TargetBlend;
	DisabledBlend.Animated = TargetBlend;

	if (bEffectiveDisabled && bIsOpen)
	{
		bIsOpen = false;
		OnStateChanged.Broadcast(false);
	}

	if (bInstant)
	{
		DisabledBlend.Current = TargetBlend;
		AnimEngine.SnapToState(*this, EUIAnimDirection::Reverse);
		return;
	}

	if (AnimEngine.bIsAnimPlaying)
	{
		AnimEngine.HotSwap(*this, EUIAnimHotSwapTimePolicy::FullDuration);
	}
	else
	{
		AnimEngine.LogicalTimelinePos = 1.0f;
		AnimEngine.Play(*this, EUIAnimDirection::Reverse, false, false);
	}
}

void UAnimDropdownWidget::SetHeaderText(const FText& NewText)
{
	DropdownConfig.HeaderText = NewText;
	if (HeaderTextBlock.IsValid())
	{
		HeaderTextBlock->SetText(NewText);
	}
}

FReply UAnimDropdownWidget::HandleHeaderClicked()
{
	Toggle();
	return FReply::Handled();
}

void UAnimDropdownWidget::ApplyCoreAnim(float CurrentAlpha)
{
	const float D = FMath::Clamp(DisabledBlend.GetCurrent(), 0.0f, 1.0f);

	const FLinearColor FinalBg = FMath::Lerp(DropdownConfig.HeaderStyle.BorderColor.GetCurrent(), DropdownConfig.DisabledHeaderColor, D);
	const FLinearColor FinalOut = FMath::Lerp(DropdownConfig.HeaderStyle.OutlineColor.GetCurrent(), DropdownConfig.DisabledHeaderOutlineColor, D);
	const FLinearColor FinalText = FMath::Lerp(DropdownConfig.HeaderTextColor.GetCurrent(), DropdownConfig.DisabledHeaderTextColor, D);

	HeaderBrush.TintColor = FSlateColor(FinalBg);
	HeaderBrush.OutlineSettings.Color = FSlateColor(FinalOut);

	if (HeaderBorder.IsValid())
	{
		HeaderBorder->SetBorderImage(&HeaderBrush);
	}
	if (HeaderTextBlock.IsValid())
	{
		HeaderTextBlock->SetColorAndOpacity(FSlateColor(FinalText));
	}
	if (ArrowImage.IsValid())
	{
		if (DropdownConfig.bTintArrowWithHeaderColor)
		{
			ArrowImage->SetColorAndOpacity(FSlateColor(FinalText));
		}
		else
		{
			const FLinearColor BaseArrowColor = DropdownConfig.ArrowBrush.TintColor.GetSpecifiedColor();
			const FLinearColor FinalArrowColor = FMath::Lerp(BaseArrowColor, DropdownConfig.DisabledHeaderTextColor, D);
			ArrowImage->SetColorAndOpacity(FSlateColor(FinalArrowColor));
		}
	}
	if (ArrowPivotBox.IsValid())
	{
		const float Rad = FMath::DegreesToRadians(ArrowRotation.GetCurrent());
		ArrowPivotBox->SetRenderTransform(FSlateRenderTransform(FQuat2D(Rad)));
	}

	const bool bHasContent = (GetContent() != nullptr);
	const float CurHeight = bHasContent ? FMath::Max(0.0f, AnimatedHeight.GetCurrent()) : 0.0f;
	const float CurSpacing = bHasContent ? FMath::Max(0.0f, AnimatedSpacing.GetCurrent()) : 0.0f;

	if (HeaderBodySpacerBox.IsValid())
	{
		HeaderBodySpacerBox->SetHeightOverride(CurSpacing);
		HeaderBodySpacerBox->SetVisibility(CurSpacing > 0.1f ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
	}

	if (CollapsibleHeightBox.IsValid())
	{
		if (!bHasContent || (CurHeight <= 0.1f && !bIsOpen && !AnimEngine.bIsAnimPlaying))
		{
			CollapsibleHeightBox->SetHeightOverride(0.0f);
			CollapsibleHeightBox->SetVisibility(EVisibility::Collapsed);
		}
		else
		{
			CollapsibleHeightBox->SetVisibility(EVisibility::Visible);
			if (bIsOpen && !AnimEngine.bIsAnimPlaying && DropdownConfig.ExplicitExpandedHeight <= KINDA_SMALL_NUMBER)
			{
				CollapsibleHeightBox->SetHeightOverride(FOptionalSize());
			}
			else
			{
				CollapsibleHeightBox->SetHeightOverride(CurHeight);
			}
		}
	}
}

void UAnimDropdownWidget::InvalidateAnimPaint()
{
	if (HeaderBorder.IsValid())
	{
		HeaderBorder->Invalidate(EInvalidateWidgetReason::Paint);
	}
	if (CollapsibleHeightBox.IsValid())
	{
		CollapsibleHeightBox->Invalidate(EInvalidateWidgetReason::Layout);
	}
}

void UAnimDropdownWidget::SetDropdownConfig(const FAnimDropdownConfig& NewConfig, EUIAnimHotSwapTimePolicy HotSwapPolicy)
{
	const FLinearColor PrevBorder = DropdownConfig.HeaderStyle.BorderColor.Current;
	const FLinearColor PrevOutline = DropdownConfig.HeaderStyle.OutlineColor.Current;
	const FLinearColor PrevText = DropdownConfig.HeaderTextColor.Current;

	DropdownConfig = NewConfig;
	DropdownConfig.HeaderStyle.BorderColor.Current = PrevBorder;
	DropdownConfig.HeaderStyle.OutlineColor.Current = PrevOutline;
	DropdownConfig.HeaderTextColor.Current = PrevText;

	SyncStaticStyles();
	AnimatedSpacing.Animated = (GetContent() != nullptr) ? DropdownConfig.HeaderBodySpacing : 0.0f;
	ArrowRotation.Default = DropdownConfig.ArrowClosedAngle;
	ArrowRotation.Animated = DropdownConfig.ArrowOpenAngle;
	AnimEngine.RefreshOrHotSwap(*this, HotSwapPolicy);
}

UUIAnimThemeDataAsset* UAnimDropdownWidget::GetResolvedThemeAsset() const
{
	return UUIAnimThemeDataAsset::ResolveTheme(StyleSource, ThemePreset);
}

bool UAnimDropdownWidget::ApplyThemeIfActive(bool bPreserveLiveState)
{
	UUIAnimThemeDataAsset* Theme = GetResolvedThemeAsset();
	if (!IsValid(Theme))
	{
		return false;
	}

	// Preserve HeaderText only if customized on this instance; inherit all Theme style & behavior defaults
	const FText SavedHeaderText = DropdownConfig.HeaderText;
	const bool bHasCustomHeaderText = !SavedHeaderText.IsEmpty() && !SavedHeaderText.EqualTo(FText::FromString(TEXT("Dropdown Section")));

	const FLinearColor PrevBorder = DropdownConfig.HeaderStyle.BorderColor.Current;
	const FLinearColor PrevOutline = DropdownConfig.HeaderStyle.OutlineColor.Current;
	const FLinearColor PrevText = DropdownConfig.HeaderTextColor.Current;

	DropdownConfig = Theme->DropdownVisualConfig;
	if (bHasCustomHeaderText)
	{
		DropdownConfig.HeaderText = SavedHeaderText;
	}

	AnimBaseConfig = Theme->DropdownAnimConfig;

	if (bPreserveLiveState)
	{
		DropdownConfig.HeaderStyle.BorderColor.Current = PrevBorder;
		DropdownConfig.HeaderStyle.OutlineColor.Current = PrevOutline;
		DropdownConfig.HeaderTextColor.Current = PrevText;
	}
	return true;
}

void UAnimDropdownWidget::RefreshFromTheme()
{
	if (ApplyThemeIfActive(true))
	{
		SyncStaticStyles();
		AnimEngine.InitializeForOwner(*this);
		const bool bDisabled = IsEffectivelyDisabled();
		AnimatedHeight.Animated = bDisabled ? 0.0f : MeasureExpandedHeight();
		AnimatedSpacing.Animated = bDisabled ? 0.0f : DropdownConfig.HeaderBodySpacing;
		ArrowRotation.Default = DropdownConfig.ArrowClosedAngle;
		ArrowRotation.Animated = DropdownConfig.ArrowOpenAngle;

		if (IsDesignTime() && !AnimEngine.bIsAnimPlaying)
		{
			bIsOpen = !bDisabled && DropdownConfig.bDesignTimeOpen;
			AnimEngine.SnapToState(*this, bIsOpen ? EUIAnimDirection::Forward : EUIAnimDirection::Reverse);
		}
		else
		{
			AnimEngine.RefreshOrHotSwap(*this);
		}
	}
}

void UAnimDropdownWidget::CopyActiveThemeToLocal()
{
	if (ApplyThemeIfActive(false))
	{
		Modify();
		SynchronizeProperties();
	}
}

#if WITH_EDITOR
const FText UAnimDropdownWidget::GetPaletteCategory()
{
	return LOCTEXT("ReactiveUIPaletteCategory", "Reactive UI");
}

void UAnimDropdownWidget::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	for (TObjectIterator<UAnimDropdownWidget> It; It; ++It)
	{
		UAnimDropdownWidget* Instance = *It;
		if (!IsValid(Instance) || Instance->GetClass() != GetClass() || !Instance->IsDesignTime())
		{
			continue;
		}
		if (Instance != this && Instance->GetFName() != GetFName())
		{
			continue;
		}

		Instance->StyleSource = StyleSource;
		Instance->ThemePreset = ThemePreset;
		Instance->DropdownConfig = DropdownConfig;
		Instance->AnimBaseConfig = AnimBaseConfig;
		Instance->bManuallyDisabled = bManuallyDisabled;
		Instance->ApplyThemeIfActive(false);

		Instance->SyncStaticStyles();
		Instance->AnimEngine.InitializeForOwner(*Instance);

		const bool bDisabled = Instance->IsEffectivelyDisabled();
		const float DisabledTarget = bDisabled ? 1.0f : 0.0f;
		Instance->DisabledBlend.Default = DisabledTarget;
		Instance->DisabledBlend.Animated = DisabledTarget;
		Instance->AnimatedHeight.Animated = bDisabled ? 0.0f : Instance->MeasureExpandedHeight();
		Instance->AnimatedSpacing.Animated = bDisabled ? 0.0f : Instance->DropdownConfig.HeaderBodySpacing;
		Instance->ArrowRotation.Default = Instance->DropdownConfig.ArrowClosedAngle;
		Instance->ArrowRotation.Animated = Instance->DropdownConfig.ArrowOpenAngle;

		if (Instance->AnimEngine.bIsAnimPlaying)
		{
			FUIAnimEngine::ApplyEditorPropertyChange(*Instance, PropertyChangedEvent);
		}
		else
		{
			Instance->bIsOpen = !bDisabled && Instance->DropdownConfig.bDesignTimeOpen;
			Instance->DisabledBlend.Current = DisabledTarget;
			Instance->AnimEngine.SnapToState(*Instance, Instance->bIsOpen ? EUIAnimDirection::Forward : EUIAnimDirection::Reverse);
		}
	}
}
#endif

#undef LOCTEXT_NAMESPACE
