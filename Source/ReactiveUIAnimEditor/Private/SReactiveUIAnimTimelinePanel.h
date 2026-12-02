// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class IDetailsView;
class IUIAnimPlayableInterface;

/**
 * Lightweight Slate leaf widget that draws the baked 64-sample MasterCurveLUT and live playhead.
 */
class SReactiveCurveGraphWidget : public SLeafWidget
{
public:
	static constexpr float GraphPadX = 12.0f;
	static constexpr float GraphPadY = 12.0f;

	SLATE_BEGIN_ARGS(SReactiveCurveGraphWidget) {}
		SLATE_ATTRIBUTE(TWeakObjectPtr<UObject>, TargetObject)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		return FVector2D(300.0f, 140.0f);
	}

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled
	) const override;

private:
	TAttribute<TWeakObjectPtr<UObject>> TargetObjectAttr;
};

/**
 * Native Unreal Editor dockable tab ("Reactive UI Animator").
 */
class SReactiveUIAnimTimelinePanel : public SCompoundWidget
{
public:
	static const FName EmbeddedDetailsViewId;

	SLATE_BEGIN_ARGS(SReactiveUIAnimTimelinePanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Assigns the edited widget template/instance, syncs Loop/Ping-Pong toggles, and updates Details View. */
	void SetTargetObject(UObject* InTargetObject);

	/** Called by the Editor module when the Animator tab is closed to stop Animator-started playback if configured. */
	void HandleTabClosed();

private:
	IUIAnimPlayableInterface* GetPrimaryLiveAnim() const;
	TWeakObjectPtr<UObject> GetPrimaryLiveObject() const;

	TSharedRef<SWidget> BuildWidgetPickerMenu();
	TSharedRef<SWidget> BuildDesignerHoverModeMenu();
	FText GetDesignerHoverModeLabel() const;

	FReply OnPlayForwardClicked();
	FReply OnPlayReverseClicked();
	FReply OnPauseClicked();
	FReply OnStopResetClicked();

	void OnLoopToggleChanged(ECheckBoxState NewState);
	void OnPingPongToggleChanged(ECheckBoxState NewState);
	void OnScrubValueChanged(float NewPos);

	float GetScrubValue() const;
	FText GetTargetLabelText() const;
	FText GetStatusReadoutText() const;

	bool IsPropertyVisibleInAnimator(const struct FPropertyAndParent& PropertyAndParent) const;

private:
	TWeakObjectPtr<UObject> TargetTemplateObject;
	TSharedPtr<IDetailsView> AnimDetailsView;

	bool bPreviewLoop = false;
	bool bPreviewPingPong = false;

	/** Tracks whether the current playback session was initiated from this Animator tab. */
	bool bStartedPlaybackFromAnimator = false;
};
