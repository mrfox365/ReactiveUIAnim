// Copyright Epic Games, Inc. All Rights Reserved.

#include "ReactiveUIAnimEditorModule.h"
#include "SReactiveUIAnimTimelinePanel.h"
#include "UIAnimDetailsCustomization.h"
#include "UIAnimSettings.h"
#include "UIAnimWidgetBase.h"
#include "Animations/UIAnimBorderWidget.h"
#include "Animations/AnimContentWidget.h"
#include "Animations/AnimMaterialEffectWidget.h"
#include "Animations/AnimTransformWidget.h"
#include "Animations/AnimTransitionBoxWidget.h"
#include "Widgets/AnimButtonWidget.h"
#include "Widgets/AnimDropdownWidget.h"
#include "Widgets/AnimStarNetworkWidget.h"
#include "Components/Widget.h"
#include "Components/PanelWidget.h"
#include "Components/CanvasPanelSlot.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "PropertyEditorModule.h"
#include "Styling/AppStyle.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/SavePackage.h"

#define LOCTEXT_NAMESPACE "FReactiveUIAnimEditorModule"

const FName FReactiveUIAnimEditorModule::TimelineTabName(TEXT("ReactiveUIAnimTimeline"));

void FReactiveUIAnimEditorModule::StartupModule()
{
	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");

	PropertyModule.RegisterCustomClassLayout(
		UUIAnimWidgetBase::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FUIAnimDetailsCustomization::MakeInstance)
	);

	const TArray<FName> CustomLayoutClasses = {
		UUIAnimBorderWidget::StaticClass()->GetFName(),
		UAnimContentWidget::StaticClass()->GetFName(),
		UAnimMaterialEffectWidget::StaticClass()->GetFName(),
		UAnimTransformWidget::StaticClass()->GetFName(),
		UAnimTransitionBoxWidget::StaticClass()->GetFName(),
		UAnimButtonWidget::StaticClass()->GetFName(),
		UAnimDropdownWidget::StaticClass()->GetFName(),
		UAnimStarNetworkWidget::StaticClass()->GetFName()
	};
	for (const FName& ClassName : CustomLayoutClasses)
	{
		PropertyModule.RegisterCustomClassLayout(
			ClassName,
			FOnGetDetailCustomizationInstance::CreateStatic(&FUIAnimDetailsCustomization::MakeInstance)
		);
	}

	PropertyModule.NotifyCustomizationModuleChanged();

	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
		TimelineTabName,
		FOnSpawnTab::CreateRaw(this, &FReactiveUIAnimEditorModule::OnSpawnTimelineTab)
	)
	.SetDisplayName(LOCTEXT("ReactiveUIAnimTabTitle", "Reactive UI Animator"))
	.SetTooltipText(LOCTEXT("ReactiveUIAnimTabTooltip", "Timeline scrubber, curve preview, and parameter editor for Reactive UI Animations."))
	.SetGroup(WorkspaceMenu::GetMenuStructure().GetDeveloperToolsMiscCategory())
	.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Viewports"));

	// Lightweight 30Hz check for optional live UMG Designer Hover testing
	HoverTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateRaw(this, &FReactiveUIAnimEditorModule::TickDesignerHover),
		0.033f
	);

	if (GIsEditor && !IsRunningCommandlet())
	{
		AssetInitTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateRaw(this, &FReactiveUIAnimEditorModule::OnDeferredEnsureBuiltInAssets),
			1.0f
		);
	}
}

void FReactiveUIAnimEditorModule::ShutdownModule()
{
	if (HoverTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(HoverTickerHandle);
		HoverTickerHandle.Reset();
	}

	if (AssetInitTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(AssetInitTickerHandle);
		AssetInitTickerHandle.Reset();
	}

	CurrentlyHoveredDesignerWidgets.Empty();
	DesignerHoverOptInNames.Empty();

	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TimelineTabName);

	if (FModuleManager::Get().IsModuleLoaded("PropertyEditor"))
	{
		FPropertyEditorModule& PropertyModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
		PropertyModule.UnregisterCustomClassLayout(UUIAnimWidgetBase::StaticClass()->GetFName());
		PropertyModule.UnregisterCustomClassLayout(UUIAnimBorderWidget::StaticClass()->GetFName());
		PropertyModule.UnregisterCustomClassLayout(UAnimContentWidget::StaticClass()->GetFName());
		PropertyModule.UnregisterCustomClassLayout(UAnimMaterialEffectWidget::StaticClass()->GetFName());
		PropertyModule.UnregisterCustomClassLayout(UAnimTransformWidget::StaticClass()->GetFName());
		PropertyModule.UnregisterCustomClassLayout(UAnimTransitionBoxWidget::StaticClass()->GetFName());
		PropertyModule.UnregisterCustomClassLayout(UAnimButtonWidget::StaticClass()->GetFName());
		PropertyModule.UnregisterCustomClassLayout(UAnimDropdownWidget::StaticClass()->GetFName());
		PropertyModule.UnregisterCustomClassLayout(UAnimStarNetworkWidget::StaticClass()->GetFName());
		PropertyModule.NotifyCustomizationModuleChanged();
	}
}

TSharedRef<SDockTab> FReactiveUIAnimEditorModule::OnSpawnTimelineTab(const FSpawnTabArgs& SpawnTabArgs)
{
	TSharedRef<SReactiveUIAnimTimelinePanel> Panel = SNew(SReactiveUIAnimTimelinePanel);
	ActiveTimelinePanel = Panel;

	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		.OnTabClosed(SDockTab::FOnTabClosedCallback::CreateRaw(this, &FReactiveUIAnimEditorModule::OnTimelineTabClosed))
		[
			Panel
		];
}

void FReactiveUIAnimEditorModule::OnTimelineTabClosed(TSharedRef<SDockTab> ClosedTab)
{
	if (TSharedPtr<SReactiveUIAnimTimelinePanel> Panel = ActiveTimelinePanel.Pin())
	{
		Panel->HandleTabClosed();
	}
	ActiveTimelinePanel.Reset();
}

void FReactiveUIAnimEditorModule::OpenAnimatorTabForObject(UObject* TargetWidget)
{
	TSharedPtr<SDockTab> Tab = FGlobalTabmanager::Get()->TryInvokeTab(TimelineTabName);
	if (FReactiveUIAnimEditorModule* Module = FModuleManager::GetModulePtr<FReactiveUIAnimEditorModule>("ReactiveUIAnimEditor"))
	{
		if (TSharedPtr<SReactiveUIAnimTimelinePanel> Panel = Module->ActiveTimelinePanel.Pin())
		{
			Panel->SetTargetObject(TargetWidget);
		}
	}
}

bool FReactiveUIAnimEditorModule::IsWidgetOptedInForDesignerHover(FName WidgetFName)
{
	if (const FReactiveUIAnimEditorModule* Module = FModuleManager::GetModulePtr<FReactiveUIAnimEditorModule>("ReactiveUIAnimEditor"))
	{
		return Module->DesignerHoverOptInNames.Contains(WidgetFName);
	}
	return false;
}

void FReactiveUIAnimEditorModule::SetWidgetOptedInForDesignerHover(FName WidgetFName, bool bOptIn)
{
	if (FReactiveUIAnimEditorModule* Module = FModuleManager::GetModulePtr<FReactiveUIAnimEditorModule>("ReactiveUIAnimEditor"))
	{
		if (bOptIn)
		{
			Module->DesignerHoverOptInNames.Add(WidgetFName);
		}
		else
		{
			Module->DesignerHoverOptInNames.Remove(WidgetFName);
		}
	}
}

bool FReactiveUIAnimEditorModule::TickDesignerHover(float DeltaTime)
{
	const UReactiveUIAnimSettings* Settings = GetDefault<UReactiveUIAnimSettings>();
	const EUIAnimDesignerHoverMode Mode = Settings ? Settings->DesignerHoverMode : EUIAnimDesignerHoverMode::Disabled;

	if (Mode == EUIAnimDesignerHoverMode::Disabled || !FSlateApplication::IsInitialized())
	{
		if (CurrentlyHoveredDesignerWidgets.Num() > 0)
		{
			for (const TWeakObjectPtr<UObject>& WeakObj : CurrentlyHoveredDesignerWidgets)
			{
				if (UObject* Obj = WeakObj.Get())
				{
					if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
					{
						Anim->GetAnimEngine().Play(*Anim, EUIAnimDirection::Reverse, false, false);
					}
				}
			}
			CurrentlyHoveredDesignerWidgets.Empty();
		}
		return true;
	}

	const FVector2D CursorPos = FSlateApplication::Get().GetCursorPos();

	// 1. Collect all eligible live design-time widgets currently under the cursor
	TArray<UWidget*> EligibleWidgets;
	TArray<UWidget*> HitWidgets;

	for (TObjectIterator<UWidget> It; It; ++It)
	{
		UWidget* Candidate = *It;
		if (!IsValid(Candidate) || !Candidate->IsDesignTime() || !Candidate->GetCachedWidget().IsValid())
		{
			continue;
		}
		if (!Candidate->GetClass()->ImplementsInterface(UUIAnimPlayableInterface::StaticClass()))
		{
			continue;
		}

		IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Candidate);
		if (!Anim || !Anim->GetAnimBaseConfig().bIsHoverAnim)
		{
			continue;
		}

		EligibleWidgets.Add(Candidate);

		const bool bAllowedByMode =
			(Mode == EUIAnimDesignerHoverMode::AllWidgets) ||
			(Mode == EUIAnimDesignerHoverMode::OptInWidgetsOnly && DesignerHoverOptInNames.Contains(Candidate->GetFName()));

		const FGeometry& Geo = Candidate->GetCachedGeometry();
		if (bAllowedByMode && (Geo.GetAbsoluteSize().SizeSquared() > 1.0f) && Geo.IsUnderLocation(CursorPos))
		{
			HitWidgets.Add(Candidate);
		}
	}

	// Helper: returns true if TopWidget is visually in front of BottomWidget (descendant or higher ZOrder/slot index)
	auto IsWidgetInFrontOf = [](const UWidget* TopWidget, const UWidget* BottomWidget) -> bool
	{
		if (TopWidget == BottomWidget)
		{
			return false;
		}

		// Case A: TopWidget is a descendant of BottomWidget
		const UWidget* Walk = TopWidget->GetParent();
		while (Walk)
		{
			if (Walk == BottomWidget)
			{
				return true;
			}
			Walk = Walk->GetParent();
		}

		// Case B: Siblings in the same parent panel -> compare Canvas ZOrder, then child index
		if (TopWidget->GetParent() && TopWidget->GetParent() == BottomWidget->GetParent())
		{
			const UCanvasPanelSlot* TopCanvasSlot = Cast<UCanvasPanelSlot>(TopWidget->Slot);
			const UCanvasPanelSlot* BotCanvasSlot = Cast<UCanvasPanelSlot>(BottomWidget->Slot);
			if (TopCanvasSlot && BotCanvasSlot && TopCanvasSlot->GetZOrder() != BotCanvasSlot->GetZOrder())
			{
				return TopCanvasSlot->GetZOrder() > BotCanvasSlot->GetZOrder();
			}
			const UPanelWidget* SharedParent = TopWidget->GetParent();
			return SharedParent->GetChildIndex(TopWidget) > SharedParent->GetChildIndex(BottomWidget);
		}

		return false;
	};

	// 2. Apply occlusion: if a front widget under cursor has bBlockParentHover == true, occlude widgets behind it
	TSet<UWidget*> EffectiveHoveredWidgets;
	for (UWidget* Candidate : HitWidgets)
	{
		bool bOccluded = false;
		for (UWidget* Other : HitWidgets)
		{
			if (Other == Candidate)
			{
				continue;
			}
			const IUIAnimPlayableInterface* OtherAnim = Cast<IUIAnimPlayableInterface>(Other);
			if (OtherAnim && OtherAnim->GetAnimBaseConfig().bBlockParentHover && IsWidgetInFrontOf(Other, Candidate))
			{
				bOccluded = true;
				break;
			}
		}

		if (!bOccluded)
		{
			EffectiveHoveredWidgets.Add(Candidate);
		}
	}

	// 3. Dispatch enter/leave transitions
	for (UWidget* Candidate : EligibleWidgets)
	{
		IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Candidate);
		const TWeakObjectPtr<UObject> WeakKey(Candidate);
		const bool bIsHoveredNow = EffectiveHoveredWidgets.Contains(Candidate);
		const bool bWasHovered = CurrentlyHoveredDesignerWidgets.Contains(WeakKey);

		if (bIsHoveredNow && !bWasHovered)
		{
			CurrentlyHoveredDesignerWidgets.Add(WeakKey);
			Anim->GetAnimEngine().InitializeForOwner(*Anim);
			Anim->GetAnimEngine().Play(
				*Anim,
				EUIAnimDirection::Forward,
				Anim->GetAnimBaseConfig().bHoverLooping,
				Anim->GetAnimBaseConfig().bHoverPingPong
			);
		}
		else if (!bIsHoveredNow && bWasHovered)
		{
			CurrentlyHoveredDesignerWidgets.Remove(WeakKey);
			Anim->GetAnimEngine().Play(*Anim, EUIAnimDirection::Reverse, false, false);
		}
	}

	// Clean up stale weak pointers
	for (auto It = CurrentlyHoveredDesignerWidgets.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}

	return true;
}

TArray<UObject*> FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(UObject* TemplateObj)
{
	TArray<UObject*> Results;
	if (!IsValid(TemplateObj))
	{
		return Results;
	}

	const UClass* TargetClass = TemplateObj->GetClass();
	const FName TargetName = TemplateObj->GetFName();

	for (TObjectIterator<UWidget> It; It; ++It)
	{
		UWidget* Candidate = *It;
		if (!IsValid(Candidate) || Candidate->GetClass() != TargetClass || !Candidate->IsDesignTime())
		{
			continue;
		}
		if (!Candidate->GetClass()->ImplementsInterface(UUIAnimPlayableInterface::StaticClass()))
		{
			continue;
		}
		if (Candidate == TemplateObj || Candidate->GetFName() == TargetName)
		{
			if (Candidate->GetCachedWidget().IsValid())
			{
				Results.AddUnique(Candidate);
			}
		}
	}

	if (Results.Num() == 0 && TemplateObj->GetClass()->ImplementsInterface(UUIAnimPlayableInterface::StaticClass()))
	{
		Results.Add(TemplateObj);
	}

	return Results;
}


bool FReactiveUIAnimEditorModule::OnDeferredEnsureBuiltInAssets(float DeltaTime)
{
	EnsureDefaultEdgeFadeMaterialExists();
	AssetInitTickerHandle.Reset();
	return false; // One-shot
}

void FReactiveUIAnimEditorModule::EnsureDefaultEdgeFadeMaterialExists()
{
	const FString PackageName = TEXT("/ReactiveUIAnim/Materials/M_UI_EdgeFade");
	if (FPackageName::DoesPackageExist(PackageName))
	{
		return;
	}

	UPackage* Package = CreatePackage(*PackageName);
	if (!Package)
	{
		return;
	}
	Package->FullyLoad();

	UMaterial* Material = NewObject<UMaterial>(Package, TEXT("M_UI_EdgeFade"), RF_Public | RF_Standalone);
	if (!Material)
	{
		return;
	}

	Material->MaterialDomain = MD_UI;
	Material->BlendMode = BLEND_Translucent;

	// Retainer texture sample parameter ("Texture")
	UMaterialExpressionTextureSampleParameter2D* TexSample = NewObject<UMaterialExpressionTextureSampleParameter2D>(Material);
	TexSample->ParameterName = TEXT("Texture");
	TexSample->SamplerType = SAMPLERTYPE_Color;
	TexSample->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
	TexSample->MaterialExpressionEditorX = -320;
	TexSample->MaterialExpressionEditorY = -120;
	Material->GetExpressionCollection().AddExpression(TexSample);

	// TextureCoordinate (UV0)
	UMaterialExpressionTextureCoordinate* TexCoord = NewObject<UMaterialExpressionTextureCoordinate>(Material);
	TexCoord->CoordinateIndex = 0;
	TexCoord->MaterialExpressionEditorX = -760;
	TexCoord->MaterialExpressionEditorY = 80;
	Material->GetExpressionCollection().AddExpression(TexCoord);

	// WidgetSize_X & WidgetSize_Y (driven automatically by UAnimMaterialSizeLibrary)
	UMaterialExpressionScalarParameter* SizeXParam = NewObject<UMaterialExpressionScalarParameter>(Material);
	SizeXParam->ParameterName = TEXT("WidgetSize_X");
	SizeXParam->DefaultValue = 200.0f;
	SizeXParam->MaterialExpressionEditorX = -760;
	SizeXParam->MaterialExpressionEditorY = 180;
	Material->GetExpressionCollection().AddExpression(SizeXParam);

	UMaterialExpressionScalarParameter* SizeYParam = NewObject<UMaterialExpressionScalarParameter>(Material);
	SizeYParam->ParameterName = TEXT("WidgetSize_Y");
	SizeYParam->DefaultValue = 100.0f;
	SizeYParam->MaterialExpressionEditorX = -760;
	SizeYParam->MaterialExpressionEditorY = 260;
	Material->GetExpressionCollection().AddExpression(SizeYParam);

	// FadeOffsets VectorParameter (R:Left, G:Top, B:Right, A:Bottom in pixels)
	UMaterialExpressionVectorParameter* FadeOffsetsParam = NewObject<UMaterialExpressionVectorParameter>(Material);
	FadeOffsetsParam->ParameterName = TEXT("FadeOffsets");
	FadeOffsetsParam->DefaultValue = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);
	FadeOffsetsParam->MaterialExpressionEditorX = -760;
	FadeOffsetsParam->MaterialExpressionEditorY = 360;
	Material->GetExpressionCollection().AddExpression(FadeOffsetsParam);

	// Custom HLSL node computing 4-side pixel-accurate inner gradient fade mask
	UMaterialExpressionCustom* CustomExpr = NewObject<UMaterialExpressionCustom>(Material);
	CustomExpr->Description = TEXT("4-Side Pixel Edge Fade");
	CustomExpr->OutputType = CMOT_Float1;
	CustomExpr->Code = TEXT(
		"float2 sz = max(float2(SizeX, SizeY), float2(1.0, 1.0));\n"
		"float2 px = UV * sz;\n"
		"float2 invPx = sz - px;\n"
		"float fL = (FadeL > 0.001) ? saturate(px.x / FadeL) : 1.0;\n"
		"float fT = (FadeT > 0.001) ? saturate(px.y / FadeT) : 1.0;\n"
		"float fR = (FadeR > 0.001) ? saturate(invPx.x / FadeR) : 1.0;\n"
		"float fB = (FadeB > 0.001) ? saturate(invPx.y / FadeB) : 1.0;\n"
		"return fL * fT * fR * fB;"
	);
	CustomExpr->MaterialExpressionEditorX = -420;
	CustomExpr->MaterialExpressionEditorY = 180;
	CustomExpr->Inputs.Reset();

	auto AddCustomInput = [CustomExpr](const TCHAR* Name, UMaterialExpression* Expr, int32 OutIdx)
	{
		FCustomInput& In = CustomExpr->Inputs.AddDefaulted_GetRef();
		In.InputName = FName(Name);
		In.Input.Expression = Expr;
		In.Input.OutputIndex = OutIdx;
	};

	AddCustomInput(TEXT("UV"), TexCoord, 0);
	AddCustomInput(TEXT("SizeX"), SizeXParam, 0);
	AddCustomInput(TEXT("SizeY"), SizeYParam, 0);
	AddCustomInput(TEXT("FadeL"), FadeOffsetsParam, 1); // R
	AddCustomInput(TEXT("FadeT"), FadeOffsetsParam, 2); // G
	AddCustomInput(TEXT("FadeR"), FadeOffsetsParam, 3); // B
	AddCustomInput(TEXT("FadeB"), FadeOffsetsParam, 4); // A
	Material->GetExpressionCollection().AddExpression(CustomExpr);

	// Multiply Texture Alpha (OutputIndex 4) by Edge Fade Mask
	UMaterialExpressionMultiply* MulExpr = NewObject<UMaterialExpressionMultiply>(Material);
	MulExpr->A.Expression = TexSample;
	MulExpr->A.OutputIndex = 4;
	MulExpr->B.Expression = CustomExpr;
	MulExpr->B.OutputIndex = 0;
	MulExpr->MaterialExpressionEditorX = -160;
	MulExpr->MaterialExpressionEditorY = 120;
	Material->GetExpressionCollection().AddExpression(MulExpr);

	if (UMaterialEditorOnlyData* EditorData = Material->GetEditorOnlyData())
	{
		EditorData->EmissiveColor.Expression = TexSample;
		EditorData->EmissiveColor.OutputIndex = 0;
		EditorData->Opacity.Expression = MulExpr;
		EditorData->Opacity.OutputIndex = 0;
	}

	Material->PreEditChange(nullptr);
	Material->PostEditChange();

	FAssetRegistryModule::AssetCreated(Material);
	Package->MarkPackageDirty();

	FString PackageFilename;
	if (FPackageName::TryConvertLongPackageNameToFilename(PackageName, PackageFilename, FPackageName::GetAssetPackageExtension()))
	{
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(PackageFilename), true);
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		SaveArgs.SaveFlags = SAVE_NoError;
		UPackage::SavePackage(Package, Material, *PackageFilename, SaveArgs);
	}

	// Refresh any already-open TransitionBox instances in UMG Designer
	for (TObjectIterator<UAnimTransitionBoxWidget> It; It; ++It)
	{
		if (IsValid(*It))
		{
			It->SynchronizeProperties();
		}
	}
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FReactiveUIAnimEditorModule, ReactiveUIAnimEditor)
