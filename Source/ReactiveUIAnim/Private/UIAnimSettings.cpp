// Copyright Epic Games, Inc. All Rights Reserved.

#include "UIAnimSettings.h"

#if WITH_EDITOR
#include "UIAnimThemeDataAsset.h"

void UReactiveUIAnimSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	const FName PropName = PropertyChangedEvent.GetPropertyName();
	if (PropName == GET_MEMBER_NAME_CHECKED(UReactiveUIAnimSettings, DefaultTheme))
	{
		UUIAnimThemeDataAsset::BroadcastThemeRefreshToAllWidgets();
	}
}
#endif
