// Copyright Epic Games, Inc. All Rights Reserved.

#include "MaterialSize/AnimMaterialSizeLibrary.h"
#include "MaterialSize/AnimMaterialSizeSubsystem.h"
#include "Components/Widget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace
{
	UAnimMaterialSizeSubsystem* ResolveSizeSubsystem(const UWidget* Widget)
	{
		if (!IsValid(Widget))
		{
			return nullptr;
		}
		if (UWorld* World = Widget->GetWorld())
		{
			if (UGameInstance* GI = World->GetGameInstance())
			{
				return GI->GetSubsystem<UAnimMaterialSizeSubsystem>();
			}
		}
		return nullptr;
	}
}

bool UAnimMaterialSizeLibrary::SetupWidgetMaterialSize(
	UWidget* Widget,
	FName WidthParameter,
	FName HeightParameter,
	float UpdateInterval)
{
	return SetupWidgetMaterialSizeWithMID(
		Widget,
		UAnimMaterialSizeSubsystem::GetOrCreateUIMaterial(Widget),
		WidthParameter,
		HeightParameter,
		UpdateInterval
	);
}

bool UAnimMaterialSizeLibrary::SetupWidgetMaterialSizeWithMID(
	UWidget* Widget,
	UMaterialInstanceDynamic* ExplicitMID,
	FName WidthParameter,
	FName HeightParameter,
	float UpdateInterval)
{
	if (!IsValid(Widget) || !IsValid(ExplicitMID))
	{
		return false;
	}

	if (UAnimMaterialSizeSubsystem* Subsystem = ResolveSizeSubsystem(Widget))
	{
		return Subsystem->RegisterWidgetWithMID(Widget, ExplicitMID, WidthParameter, HeightParameter, UpdateInterval);
	}

	// Design-Time (UMG Designer) fallback with continuous resize/zoom tracking
	return UAnimMaterialSizeSubsystem::RegisterDesignTimeWidget(Widget, ExplicitMID, WidthParameter, HeightParameter, UpdateInterval);
}

void UAnimMaterialSizeLibrary::StopWidgetMaterialSize(UWidget* Widget)
{
	UAnimMaterialSizeSubsystem::UnregisterDesignTimeWidget(Widget);

	if (UAnimMaterialSizeSubsystem* Subsystem = ResolveSizeSubsystem(Widget))
	{
		Subsystem->UnregisterWidget(Widget);
	}
}
