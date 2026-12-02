// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Modules/ModuleManager.h"

class SDockTab;
class FSpawnTabArgs;
class SReactiveUIAnimTimelinePanel;

/**
 * Editor module for ReactiveUIAnim.
 * Registers the dockable "Reactive UI Animator" tab, Details Panel customizations,
 * optional live Designer Hover tracking, and auto-generates built-in plugin materials.
 */
class FReactiveUIAnimEditorModule : public IModuleInterface
{
public:
	static const FName TimelineTabName;

	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	/** Opens (or brings to front) the Reactive UI Animator tab and focuses it on TargetWidget. */
	static void OpenAnimatorTabForObject(UObject* TargetWidget);

	/** Finds all live Design-Time widget instances in UMG Designer matching TemplateObj's class and name. */
	static TArray<UObject*> FindLiveDesignTimeInstances(UObject* TemplateObj);

	/** Per-widget opt-in controls for EUIAnimDesignerHoverMode::OptInWidgetsOnly. */
	static bool IsWidgetOptedInForDesignerHover(FName WidgetFName);
	static void SetWidgetOptedInForDesignerHover(FName WidgetFName, bool bOptIn);

	/** Ensures /ReactiveUIAnim/Materials/M_UI_EdgeFade exists on disk for UAnimTransitionBoxWidget. */
	static void EnsureDefaultEdgeFadeMaterialExists();

private:
	TSharedRef<SDockTab> OnSpawnTimelineTab(const FSpawnTabArgs& SpawnTabArgs);
	void OnTimelineTabClosed(TSharedRef<SDockTab> ClosedTab);

	/** Lightweight editor ticker checking cursor geometry overlap for live UMG Designer Hover previews. */
	bool TickDesignerHover(float DeltaTime);

	/** One-shot deferred startup callback to generate built-in plugin material assets once mount points are ready. */
	bool OnDeferredEnsureBuiltInAssets(float DeltaTime);

private:
	TWeakPtr<SReactiveUIAnimTimelinePanel> ActiveTimelinePanel;
	FTSTicker::FDelegateHandle HoverTickerHandle;
	FTSTicker::FDelegateHandle AssetInitTickerHandle;

	/** Tracks which live design-time widgets are currently hovered in the UMG Designer. */
	TSet<TWeakObjectPtr<UObject>> CurrentlyHoveredDesignerWidgets;

	/** Tracks widget names explicitly opted-in for Designer Hover when DesignerHoverMode == OptInWidgetsOnly. */
	TSet<FName> DesignerHoverOptInNames;
};
