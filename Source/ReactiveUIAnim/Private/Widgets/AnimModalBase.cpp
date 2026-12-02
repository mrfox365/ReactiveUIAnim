// Copyright Epic Games, Inc. All Rights Reserved.

#include "Widgets/AnimModalBase.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "InputCoreTypes.h"
#include "UIAnimThemeDataAsset.h"
#include "UObject/UObjectIterator.h"

UAnimModalBase::UAnimModalBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
	AnimBaseConfig.bIsHoverAnim = false;
	AnimBaseConfig.AnimDuration = 0.22f;
}

TSharedRef<SWidget> UAnimModalBase::RebuildWidget()
{
	TSharedRef<SWidget> UserContent = Super::RebuildWidget();

	// Automatically wrap user Designer content with a full-screen blur + dimming backdrop
	// so BackdropIntensity and CloseOnBackdropClick work out of the box without manual BindWidget setup.
	return SNew(SOverlay)

		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SAssignNew(BuiltInBackdropBlur, SBackgroundBlur)
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Fill)
			.BlurStrength(0.0f)
			[
				SAssignNew(BuiltInBackdropBorder, SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor::Transparent)
				.Padding(0.0f)
				.OnMouseButtonDown(FPointerEventHandler::CreateUObject(this, &UAnimModalBase::HandleSlateBackdropMouseDown))
			]
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			UserContent
		];
}

void UAnimModalBase::ReleaseSlateResources(bool bReleaseChildren)
{
	BuiltInBackdropBlur.Reset();
	BuiltInBackdropBorder.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

FReply UAnimModalBase::HandleSlateBackdropMouseDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (ModalConfig.bCloseOnBackdropClick && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		CloseModal(true);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

void UAnimModalBase::ApplyBackdropPresetTargets()
{
	float TargetBlur = 4.0f;
	FLinearColor TargetColor(0.0f, 0.0f, 0.0f, 0.35f);

	switch (ModalConfig.BackdropIntensity)
	{
	case EAnimModalBackdropIntensity::VeryLight:
		TargetBlur = 2.0f;
		TargetColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.20f);
		break;

	case EAnimModalBackdropIntensity::Light:
		TargetBlur = 4.0f;
		TargetColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.35f);
		break;

	case EAnimModalBackdropIntensity::Medium:
		TargetBlur = 7.0f;
		TargetColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.55f);
		break;

	case EAnimModalBackdropIntensity::High:
		TargetBlur = 12.0f;
		TargetColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.72f);
		break;

	case EAnimModalBackdropIntensity::VeryHigh:
		TargetBlur = 18.0f;
		TargetColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.85f);
		break;

	case EAnimModalBackdropIntensity::Custom:
		TargetBlur = ModalConfig.CustomBlurStrength;
		TargetColor = ModalConfig.CustomBackdropColor;
		break;
	}

	ModalOpacity.Default = 0.0f;
	ModalOpacity.Animated = 1.0f;

	BlurStrength.Default = 0.0f;
	BlurStrength.Animated = TargetBlur;

	BackdropColor.Default = FLinearColor(TargetColor.R, TargetColor.G, TargetColor.B, 0.0f);
	BackdropColor.Animated = TargetColor;
}

void UAnimModalBase::NativePreConstruct()
{
	// Force hover disabled on modal root so child hovers or Designer Hover never trigger modal open/close
	AnimBaseConfig.bIsHoverAnim = false;

	ApplyThemeIfActive(false);
	ApplyBackdropPresetTargets();
	AnimEngine.InitializeForOwner(*this);

	// Always stay fully visible (Forward / 1.0) in UMG Designer so child widgets can be edited comfortably
	if (IsDesignTime())
	{
		AnimEngine.SnapToState(*this, EUIAnimDirection::Forward);
		return;
	}

	if (!AnimEngine.bIsAnimPlaying)
	{
		AnimEngine.SnapToState(*this, EUIAnimDirection::Reverse);
	}
}

void UAnimModalBase::NativeConstruct()
{
	Super::NativeConstruct();

	AnimBaseConfig.bIsHoverAnim = false;
	ApplyBackdropPresetTargets();
	bPendingClose = false;

	if (BackdropBorder)
	{
		BackdropBorder->OnMouseButtonDownEvent.BindUFunction(this, TEXT("HandleBackdropMouseButtonDown"));
	}

	if (ModalConfig.bAnimateOnConstruct)
	{
		OpenModal(true);
	}
	else
	{
		OpenModal(false);
	}
}

FReply UAnimModalBase::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (ModalConfig.bCloseOnEscape && InKeyEvent.GetKey() == EKeys::Escape)
	{
		CloseModal(true);
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAnimModalBase::OpenModal(bool bWithAnim)
{
	bPendingClose = false;
	ApplyBackdropPresetTargets();

	if (bWithAnim)
	{
		AnimEngine.ResetAndPlayForward(*this);
	}
	else
	{
		AnimEngine.SnapToState(*this, EUIAnimDirection::Forward);
	}
}

void UAnimModalBase::CloseModal(bool bWithAnim)
{
	if (bPendingClose)
	{
		return;
	}

	if (!bWithAnim)
	{
		FinalizeClose();
		return;
	}

	bPendingClose = true;
	OnModalCloseAnimStarted.Broadcast();
	AnimEngine.Play(*this, EUIAnimDirection::Reverse, false, false);
}

void UAnimModalBase::FinalizeClose()
{
	bPendingClose = false;
	AnimEngine.SetActive(*this, false);
	OnModalClosed.Broadcast();

	if (ModalConfig.bRemoveFromParentOnClose)
	{
		RemoveFromParent();
	}
}

FEventReply UAnimModalBase::HandleBackdropMouseButtonDown(FGeometry MyGeometry, const FPointerEvent& MouseEvent)
{
	if (ModalConfig.bCloseOnBackdropClick && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		CloseModal(true);
		return FEventReply(true);
	}
	return FEventReply(false);
}

void UAnimModalBase::NativeCoreAnim(float CurrentAlpha)
{
	SetRenderOpacity(ModalOpacity.GetCurrent());

	const float CurBlur = BlurStrength.GetCurrent();
	const FLinearColor CurColor = BackdropColor.GetCurrent();

	if (BackdropBlur)
	{
		BackdropBlur->SetBlurStrength(CurBlur);
	}
	else if (BuiltInBackdropBlur.IsValid())
	{
		BuiltInBackdropBlur->SetBlurStrength(CurBlur);
	}

	if (BackdropBorder)
	{
		BackdropBorder->SetBrushColor(CurColor);
	}
	else if (BuiltInBackdropBorder.IsValid())
	{
		BuiltInBackdropBorder->SetBorderBackgroundColor(FSlateColor(CurColor));
	}

	Super::NativeCoreAnim(CurrentAlpha);
}

void UAnimModalBase::BroadcastAnimFinished(EUIAnimDirection FinishedDirection)
{
	Super::BroadcastAnimFinished(FinishedDirection);

	if (bPendingClose && FinishedDirection == EUIAnimDirection::Reverse)
	{
		FinalizeClose();
	}
}

UUIAnimThemeDataAsset* UAnimModalBase::GetResolvedThemeAsset() const
{
	return UUIAnimThemeDataAsset::ResolveTheme(StyleSource, ThemePreset);
}

bool UAnimModalBase::ApplyThemeIfActive(bool bPreserveLiveState)
{
	UUIAnimThemeDataAsset* Theme = GetResolvedThemeAsset();
	if (!IsValid(Theme))
	{
		return false;
	}

	ModalConfig = Theme->ModalVisualConfig;

	AnimBaseConfig = Theme->ModalAnimConfig;
	AnimBaseConfig.bIsHoverAnim = false;
	return true;
}

void UAnimModalBase::RefreshFromTheme()
{
	if (ApplyThemeIfActive(true))
	{
		ApplyBackdropPresetTargets();
		AnimEngine.InitializeForOwner(*this);
		if (IsDesignTime() && !AnimEngine.bIsAnimPlaying)
		{
			AnimEngine.SnapToState(*this, EUIAnimDirection::Forward);
		}
		else
		{
			AnimEngine.RefreshOrHotSwap(*this);
		}
	}
}

void UAnimModalBase::CopyActiveThemeToLocal()
{
	if (ApplyThemeIfActive(false))
	{
		Modify();
		ApplyBackdropPresetTargets();
		if (IsDesignTime())
		{
			AnimEngine.SnapToState(*this, EUIAnimDirection::Forward);
		}
	}
}

void UAnimModalBase::SetModalConfig(const FAnimModalConfig& NewConfig, EUIAnimHotSwapTimePolicy HotSwapPolicy)
{
	ModalConfig = NewConfig;
	ApplyBackdropPresetTargets();
	AnimEngine.RefreshOrHotSwap(*this, HotSwapPolicy);
}

#if WITH_EDITOR
void UAnimModalBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	UUserWidget::PostEditChangeProperty(PropertyChangedEvent);

	for (TObjectIterator<UAnimModalBase> It; It; ++It)
	{
		UAnimModalBase* Instance = *It;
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
		Instance->ModalConfig = ModalConfig;
		Instance->AnimBaseConfig = AnimBaseConfig;
		Instance->AnimBaseConfig.bIsHoverAnim = false;
		Instance->ApplyThemeIfActive(false);
		Instance->ApplyBackdropPresetTargets();
		Instance->AnimEngine.InitializeForOwner(*Instance);

		if (Instance->AnimEngine.bIsAnimPlaying)
		{
			FUIAnimEngine::ApplyEditorPropertyChange(*Instance, PropertyChangedEvent);
		}
		else
		{
			// Keep modal fully visible in UMG Designer when idle
			Instance->AnimEngine.SnapToState(*Instance, EUIAnimDirection::Forward);
		}
	}
}
#endif
