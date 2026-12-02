// Copyright Epic Games, Inc. All Rights Reserved.

#include "Animations/AnimMaterialEffectWidget.h"
#include "MaterialSize/AnimMaterialSizeLibrary.h"
#include "UIAnimSettings.h"
#include "UIAnimThemeDataAsset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"

#define LOCTEXT_NAMESPACE "UMG"

UAnimMaterialEffectWidget::UAnimMaterialEffectWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

TSharedRef<SWidget> UAnimMaterialEffectWidget::RebuildWidget()
{
	TSharedRef<SWidget> ImageWidget = Super::RebuildWidget();

	HoverWrapperBorder = SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("NoBrush"))
		.Padding(0.0f)
		[
			ImageWidget
		];

	HoverWrapperBorder->SetOnMouseEnter(FNoReplyPointerEventHandler::CreateUObject(this, &UAnimMaterialEffectWidget::HandleSlateMouseEnter));
	HoverWrapperBorder->SetOnMouseLeave(FSimpleNoReplyPointerEventHandler::CreateUObject(this, &UAnimMaterialEffectWidget::HandleSlateMouseLeave));

	return HoverWrapperBorder.ToSharedRef();
}

void UAnimMaterialEffectWidget::SetupEffectMaterial()
{
	if (!IsValid(EffectConfig.EffectMaterial))
	{
		CachedEffectMID = nullptr;
		LastSourceMaterial = nullptr;
		UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);
		return;
	}

	if (LastSourceMaterial != EffectConfig.EffectMaterial || !IsValid(CachedEffectMID))
	{
		SetBrushFromMaterial(EffectConfig.EffectMaterial);
		CachedEffectMID = GetDynamicMaterial();
		LastSourceMaterial = EffectConfig.EffectMaterial;
	}

	if (IsValid(CachedEffectMID))
	{
		if (EffectConfig.bAutoUpdateMaterialSize)
		{
			UAnimMaterialSizeLibrary::SetupWidgetMaterialSizeWithMID(
				this,
				CachedEffectMID,
				EffectConfig.WidthParameterName,
				EffectConfig.HeightParameterName
			);
		}
		else
		{
			UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);
		}
	}
}

void UAnimMaterialEffectWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	ApplyThemeIfActive(false);
	SetupEffectMaterial();
	AnimEngine.InitializeForOwner(*this);

	if (!AnimEngine.bIsAnimPlaying)
	{
		AnimEngine.SnapToState(*this, EUIAnimDirection::Reverse);
	}
}

void UAnimMaterialEffectWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	AnimEngine.CleanupOnDestroy(*this);
	UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);
	HoverWrapperBorder.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UAnimMaterialEffectWidget::BeginDestroy()
{
	AnimEngine.CleanupOnDestroy(*this);
	UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);
	Super::BeginDestroy();
}

void UAnimMaterialEffectWidget::ApplyCoreAnim(float CurrentAlpha)
{
	if (IsValid(CachedEffectMID) && !EffectConfig.AnimParameterName.IsNone())
	{
		CachedEffectMID->SetScalarParameterValue(EffectConfig.AnimParameterName, EffectConfig.AnimValue.GetCurrent());
	}
}

void UAnimMaterialEffectWidget::InvalidateAnimPaint()
{
	if (MyImage.IsValid())
	{
		MyImage->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void UAnimMaterialEffectWidget::HandleSlateMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (AnimBaseConfig.bIsHoverAnim && !IsDesignTime())
	{
		AnimEngine.HandleHoverEnter(*this);
	}
}

void UAnimMaterialEffectWidget::HandleSlateMouseLeave(const FPointerEvent& InMouseEvent)
{
	if (AnimBaseConfig.bIsHoverAnim && !IsDesignTime())
	{
		AnimEngine.HandleHoverLeave(*this);
	}
}

void UAnimMaterialEffectWidget::SetEffectConfig(const FAnimMaterialEffectConfig& NewEffectConfig, EUIAnimHotSwapTimePolicy HotSwapPolicy)
{
	const float PrevCurrent = EffectConfig.AnimValue.Current;
	EffectConfig = NewEffectConfig;
	EffectConfig.AnimValue.Current = PrevCurrent;

	SetupEffectMaterial();
	AnimEngine.RefreshOrHotSwap(*this, HotSwapPolicy);
}

UUIAnimThemeDataAsset* UAnimMaterialEffectWidget::GetResolvedThemeAsset() const
{
	return UUIAnimThemeDataAsset::ResolveTheme(StyleSource, ThemePreset);
}

bool UAnimMaterialEffectWidget::ApplyThemeIfActive(bool bPreserveLiveState)
{
	UUIAnimThemeDataAsset* Theme = GetResolvedThemeAsset();
	if (!IsValid(Theme))
	{
		return false;
	}

	const float PrevCurrent = EffectConfig.AnimValue.Current;
	EffectConfig = Theme->MaterialEffectConfig;
	AnimBaseConfig = Theme->MaterialEffectAnimConfig;

	if (bPreserveLiveState)
	{
		EffectConfig.AnimValue.Current = PrevCurrent;
	}
	return true;
}

void UAnimMaterialEffectWidget::RefreshFromTheme()
{
	if (ApplyThemeIfActive(true))
	{
		SetupEffectMaterial();
		AnimEngine.InitializeForOwner(*this);
		AnimEngine.RefreshOrHotSwap(*this);
	}
}

void UAnimMaterialEffectWidget::CopyActiveThemeToLocal()
{
	if (ApplyThemeIfActive(false))
	{
		Modify();
		SynchronizeProperties();
	}
}

#if WITH_EDITOR
const FText UAnimMaterialEffectWidget::GetPaletteCategory()
{
	return LOCTEXT("ReactiveUIPaletteCategory", "Reactive UI");
}

void UAnimMaterialEffectWidget::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	for (TObjectIterator<UAnimMaterialEffectWidget> It; It; ++It)
	{
		UAnimMaterialEffectWidget* Instance = *It;
		if (!IsValid(Instance) || Instance->GetClass() != GetClass() || !Instance->IsDesignTime())
		{
			continue;
		}
		if (Instance != this && Instance->GetFName() != GetFName())
		{
			continue;
		}

		const float PrevCurrent = Instance->EffectConfig.AnimValue.Current;
		Instance->StyleSource = StyleSource;
		Instance->ThemePreset = ThemePreset;
		Instance->EffectConfig = EffectConfig;
		Instance->AnimBaseConfig = AnimBaseConfig;
		Instance->ApplyThemeIfActive(false);
		Instance->EffectConfig.AnimValue.Current = PrevCurrent;

		Instance->SetupEffectMaterial();
		Instance->AnimEngine.InitializeForOwner(*Instance);
		FUIAnimEngine::ApplyEditorPropertyChange(*Instance, PropertyChangedEvent);
	}
}
#endif

#undef LOCTEXT_NAMESPACE
