// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

/**
 * Customizes the "Anim Config" category in the UMG Details Panel for any Reactive UI Animation widget.
 * Injects an inline native Slate transport toolbar (Reverse, Play, Pause, Reset), a live timeline scrubber slider,
 * and an "Open Animator Tab" button without cluttering runtime classes with preview UPROPERTY fields.
 */
class FUIAnimDetailsCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;

private:
	TWeakObjectPtr<UObject> EditedTemplateObject;
};
