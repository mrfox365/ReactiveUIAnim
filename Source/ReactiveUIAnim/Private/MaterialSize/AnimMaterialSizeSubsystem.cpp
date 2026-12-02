// Copyright Epic Games, Inc. All Rights Reserved.

#include "MaterialSize/AnimMaterialSizeSubsystem.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/RetainerBox.h"
#include "Components/Widget.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"

namespace AnimMaterialSizeInternal
{
	struct FDesignTimeEntry
	{
		TWeakObjectPtr<UWidget> Widget;
		TWeakObjectPtr<UMaterialInstanceDynamic> Material;
		FName WidthParameter;
		FName HeightParameter;
		FVector2D LastSize = FVector2D(-1.0, -1.0);
		float UpdateInterval = 0.05f;
		float ElapsedTime = 0.0f;
	};

	class FDesignTimeSizeTracker
	{
	public:
		static FDesignTimeSizeTracker& Get()
		{
			static FDesignTimeSizeTracker Instance;
			return Instance;
		}

		bool Register(UWidget* Widget, UMaterialInstanceDynamic* MID, FName WidthParam, FName HeightParam, float Interval)
		{
			if (!IsValid(Widget) || !IsValid(MID))
			{
				return false;
			}

			const float SafeInterval = FMath::Max(0.016f, Interval);
			for (FDesignTimeEntry& Entry : Entries)
			{
				if (Entry.Widget.Get() == Widget)
				{
					Entry.Material = MID;
					Entry.WidthParameter = WidthParam;
					Entry.HeightParameter = HeightParam;
					Entry.UpdateInterval = SafeInterval;
					Entry.ElapsedTime = SafeInterval;
					Entry.LastSize = FVector2D(-1.0, -1.0);
					UAnimMaterialSizeSubsystem::ApplySizeToMID(Widget, MID, WidthParam, HeightParam, Entry.LastSize);
					StartTicker();
					return true;
				}
			}

			FDesignTimeEntry NewEntry;
			NewEntry.Widget = Widget;
			NewEntry.Material = MID;
			NewEntry.WidthParameter = WidthParam;
			NewEntry.HeightParameter = HeightParam;
			NewEntry.UpdateInterval = SafeInterval;
			NewEntry.ElapsedTime = SafeInterval;
			UAnimMaterialSizeSubsystem::ApplySizeToMID(Widget, MID, WidthParam, HeightParam, NewEntry.LastSize);

			Entries.Add(MoveTemp(NewEntry));
			StartTicker();
			return true;
		}

		void Unregister(UWidget* Widget)
		{
			Entries.RemoveAllSwap([Widget](const FDesignTimeEntry& E)
			{
				return !E.Widget.IsValid() || E.Widget.Get() == Widget;
			});

			if (Entries.IsEmpty() && TickerHandle.IsValid())
			{
				FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
				TickerHandle.Reset();
			}
		}

	private:
		void StartTicker()
		{
			if (!TickerHandle.IsValid())
			{
				TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
					FTickerDelegate::CreateRaw(this, &FDesignTimeSizeTracker::Tick),
					0.033f
				);
			}
		}

		bool Tick(float DeltaTime)
		{
			for (int32 i = Entries.Num() - 1; i >= 0; --i)
			{
				FDesignTimeEntry& Entry = Entries[i];
				UWidget* Widget = Entry.Widget.Get();
				UMaterialInstanceDynamic* MID = Entry.Material.Get();
				if (!IsValid(Widget) || !IsValid(MID))
				{
					Entries.RemoveAtSwap(i);
					continue;
				}

				Entry.ElapsedTime += DeltaTime;
				if (Entry.ElapsedTime < Entry.UpdateInterval)
				{
					continue;
				}

				if (UAnimMaterialSizeSubsystem::ApplySizeToMID(Widget, MID, Entry.WidthParameter, Entry.HeightParameter, Entry.LastSize))
				{
					Entry.ElapsedTime = 0.0f;
				}
			}

			if (Entries.IsEmpty())
			{
				TickerHandle.Reset();
				return false;
			}
			return true;
		}

		TArray<FDesignTimeEntry> Entries;
		FTSTicker::FDelegateHandle TickerHandle;
	};
}

void UAnimMaterialSizeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UAnimMaterialSizeSubsystem::Deinitialize()
{
	StopTicker();
	Entries.Empty();
	Super::Deinitialize();
}

void UAnimMaterialSizeSubsystem::StartTickerIfNeeded()
{
	if (!TickerHandle.IsValid())
	{
		TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UAnimMaterialSizeSubsystem::Tick),
			0.016f
		);
	}
}

void UAnimMaterialSizeSubsystem::StopTicker()
{
	if (TickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		TickerHandle.Reset();
	}
}

UMaterialInstanceDynamic* UAnimMaterialSizeSubsystem::GetOrCreateUIMaterial(UWidget* Widget)
{
	if (!IsValid(Widget))
	{
		return nullptr;
	}

	UMaterialInstanceDynamic* MID = nullptr;
	if (UImage* Image = Cast<UImage>(Widget))
	{
		MID = Image->GetDynamicMaterial();
	}
	else if (UBorder* Border = Cast<UBorder>(Widget))
	{
		MID = Border->GetDynamicMaterial();
	}
	else if (URetainerBox* RetainerBox = Cast<URetainerBox>(Widget))
	{
		MID = RetainerBox->GetEffectMaterial();
	}

	if (!IsValid(MID))
	{
		return nullptr;
	}

	UMaterial* BaseMaterial = MID->GetMaterial();
	if (!BaseMaterial || BaseMaterial->MaterialDomain != MD_UI)
	{
		return nullptr;
	}

	return MID;
}

bool UAnimMaterialSizeSubsystem::ApplySizeToMID(
	UWidget* Widget,
	UMaterialInstanceDynamic* MID,
	FName WidthParameter,
	FName HeightParameter,
	FVector2D& InOutLastSize)
{
	if (!IsValid(Widget) || !IsValid(MID))
	{
		return false;
	}

	FVector2D CurrentSize = Widget->GetCachedGeometry().GetLocalSize();
	if (CurrentSize.X <= KINDA_SMALL_NUMBER || CurrentSize.Y <= KINDA_SMALL_NUMBER)
	{
		CurrentSize = Widget->GetDesiredSize();
	}

	if (CurrentSize.X <= KINDA_SMALL_NUMBER || CurrentSize.Y <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	if (!CurrentSize.Equals(InOutLastSize, 0.05f))
	{
		MID->SetScalarParameterValue(WidthParameter, static_cast<float>(CurrentSize.X));
		MID->SetScalarParameterValue(HeightParameter, static_cast<float>(CurrentSize.Y));
		InOutLastSize = CurrentSize;
	}

	return true;
}

bool UAnimMaterialSizeSubsystem::RegisterWidget(
	UWidget* Widget,
	FName WidthParameter,
	FName HeightParameter,
	float UpdateInterval)
{
	return RegisterWidgetWithMID(Widget, GetOrCreateUIMaterial(Widget), WidthParameter, HeightParameter, UpdateInterval);
}

bool UAnimMaterialSizeSubsystem::RegisterWidgetWithMID(
	UWidget* Widget,
	UMaterialInstanceDynamic* ExplicitMID,
	FName WidthParameter,
	FName HeightParameter,
	float UpdateInterval)
{
	if (!IsValid(Widget) || !IsValid(ExplicitMID) || WidthParameter.IsNone() || HeightParameter.IsNone() || WidthParameter == HeightParameter)
	{
		return false;
	}

	const float SafeInterval = FMath::Max(0.0f, UpdateInterval);

	for (FWidgetSizeEntry& Entry : Entries)
	{
		if (Entry.Widget.Get() == Widget)
		{
			Entry.Material = ExplicitMID;
			Entry.WidthParameter = WidthParameter;
			Entry.HeightParameter = HeightParameter;
			Entry.UpdateInterval = SafeInterval;
			Entry.ElapsedTime = SafeInterval;
			Entry.LastSize = FVector2D(-1.0, -1.0);
			UpdateEntry(Entry);
			StartTickerIfNeeded();
			return true;
		}
	}

	FWidgetSizeEntry NewEntry;
	NewEntry.Widget = Widget;
	NewEntry.Material = ExplicitMID;
	NewEntry.WidthParameter = WidthParameter;
	NewEntry.HeightParameter = HeightParameter;
	NewEntry.UpdateInterval = SafeInterval;
	NewEntry.ElapsedTime = SafeInterval;
	UpdateEntry(NewEntry);

	Entries.Add(MoveTemp(NewEntry));
	StartTickerIfNeeded();
	return true;
}

void UAnimMaterialSizeSubsystem::UnregisterWidget(UWidget* Widget)
{
	Entries.RemoveAllSwap([Widget](const FWidgetSizeEntry& Entry)
	{
		return !Entry.Widget.IsValid() || Entry.Widget.Get() == Widget;
	});

	if (Entries.IsEmpty())
	{
		StopTicker();
	}
}

bool UAnimMaterialSizeSubsystem::RegisterDesignTimeWidget(
	UWidget* Widget,
	UMaterialInstanceDynamic* ExplicitMID,
	FName WidthParameter,
	FName HeightParameter,
	float UpdateInterval)
{
	UMaterialInstanceDynamic* MID = ExplicitMID ? ExplicitMID : GetOrCreateUIMaterial(Widget);
	return AnimMaterialSizeInternal::FDesignTimeSizeTracker::Get().Register(Widget, MID, WidthParameter, HeightParameter, UpdateInterval);
}

void UAnimMaterialSizeSubsystem::UnregisterDesignTimeWidget(UWidget* Widget)
{
	AnimMaterialSizeInternal::FDesignTimeSizeTracker::Get().Unregister(Widget);
}

bool UAnimMaterialSizeSubsystem::UpdateEntry(FWidgetSizeEntry& Entry)
{
	UWidget* Widget = Entry.Widget.Get();
	UMaterialInstanceDynamic* MID = Entry.Material.Get();
	if (!IsValid(Widget) || !IsValid(MID))
	{
		return false;
	}

	if (!Widget->IsVisible())
	{
		return true;
	}

	if (ApplySizeToMID(Widget, MID, Entry.WidthParameter, Entry.HeightParameter, Entry.LastSize))
	{
		Entry.ElapsedTime = 0.0f;
	}
	else
	{
		Entry.ElapsedTime = Entry.UpdateInterval;
	}

	return true;
}

bool UAnimMaterialSizeSubsystem::Tick(float DeltaTime)
{
	for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
	{
		FWidgetSizeEntry& Entry = Entries[Index];
		if (!Entry.Widget.IsValid() || !Entry.Material.IsValid())
		{
			Entries.RemoveAtSwap(Index);
			continue;
		}

		Entry.ElapsedTime += DeltaTime;
		if (Entry.UpdateInterval > 0.0f && Entry.ElapsedTime < Entry.UpdateInterval)
		{
			continue;
		}

		if (!UpdateEntry(Entry))
		{
			Entries.RemoveAtSwap(Index);
		}
	}

	if (Entries.IsEmpty())
	{
		TickerHandle.Reset();
		return false;
	}

	return true;
}
