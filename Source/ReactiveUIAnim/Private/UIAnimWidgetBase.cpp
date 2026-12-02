// Copyright Epic Games, Inc. All Rights Reserved.

#include "UIAnimWidgetBase.h"
#include "UIAnimSettings.h"
#include "UObject/UObjectIterator.h"

UUIAnimWidgetBase::UUIAnimWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bHasScriptImplementedTick = false;
}

void UUIAnimWidgetBase::NativePreConstruct()
{
	Super::NativePreConstruct();

	AnimEngine.InitializeForOwner(*this);

	if (!AnimEngine.bIsAnimPlaying)
	{
		AnimEngine.SnapToState(*this, EUIAnimDirection::Reverse);
	}
}

void UUIAnimWidgetBase::NativeConstruct()
{
	Super::NativeConstruct();

	if (!AnimEngine.bParamsDiscovered)
	{
		AnimEngine.InitializeForOwner(*this);
	}
	else
	{
		AnimEngine.MasterCurveLUT.BakeFromCurve(AnimBaseConfig.AnimCurve);
	}
}

void UUIAnimWidgetBase::NativeDestruct()
{
	AnimEngine.CleanupOnDestroy(*this);
	Super::NativeDestruct();
}

void UUIAnimWidgetBase::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);

	if (CheckIsPlayHover(InMouseEvent))
	{
		AnimEngine.HandleHoverEnter(*this);
	}
}

void UUIAnimWidgetBase::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);

	if (CheckIsPlayHover(InMouseEvent))
	{
		AnimEngine.HandleHoverLeave(*this);
	}
}

void UUIAnimWidgetBase::InvalidateAnimPaint()
{
	if (TSharedPtr<SWidget> SafeWidget = GetCachedWidget())
	{
		SafeWidget->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

#if WITH_EDITOR
void UUIAnimWidgetBase::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	for (TObjectIterator<UUIAnimWidgetBase> It; It; ++It)
	{
		UUIAnimWidgetBase* Instance = *It;
		if (!IsValid(Instance) || Instance->GetClass() != GetClass() || !Instance->IsDesignTime())
		{
			continue;
		}
		if (Instance != this && Instance->GetFName() != GetFName())
		{
			continue;
		}

		Instance->AnimBaseConfig = AnimBaseConfig;
		Instance->AnimEngine.InitializeForOwner(*Instance);
		FUIAnimEngine::ApplyEditorPropertyChange(*Instance, PropertyChangedEvent);
	}
}
#endif
