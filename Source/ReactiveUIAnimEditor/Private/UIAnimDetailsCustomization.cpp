// Copyright Epic Games, Inc. All Rights Reserved.

#include "UIAnimDetailsCustomization.h"
#include "ReactiveUIAnimEditorModule.h"
#include "SReactiveUIAnimTimelinePanel.h"
#include "UIAnimSettings.h"
#include "UIAnimSubsystem.h"
#include "UIAnimThemeDataAsset.h"
#include "Editor.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailsView.h"
#include "PropertyHandle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FUIAnimDetailsCustomization"

TSharedRef<IDetailCustomization> FUIAnimDetailsCustomization::MakeInstance()
{
	return MakeShareable(new FUIAnimDetailsCustomization);
}

void FUIAnimDetailsCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	TArray<TWeakObjectPtr<UObject>> SelectedObjects;
	DetailBuilder.GetObjectsBeingCustomized(SelectedObjects);
	if (SelectedObjects.Num() == 0 || !SelectedObjects[0].IsValid())
	{
		return;
	}

	EditedTemplateObject = SelectedObjects[0];

	bool bIsInsideAnimatorTab = false;
	if (TSharedPtr<IDetailsView> DetailsView = DetailBuilder.GetDetailsViewSharedPtr())
	{
		bIsInsideAnimatorTab = (DetailsView->GetIdentifier() == SReactiveUIAnimTimelinePanel::EmbeddedDetailsViewId);
	}

	IDetailCategoryBuilder& AnimCategory = DetailBuilder.EditCategory(
		TEXT("Anim Config"),
		LOCTEXT("AnimConfigCategory", "Anim Config"),
		ECategoryPriority::Important
	);

	// Unified Theme Header Row: [StyleSource Dropdown] [Active Theme Name] [Open]
	// Switching from ProjectTheme / ThemePreset -> CustomLocal automatically snapshots all Theme values into local config.
	TSharedPtr<IPropertyHandle> StyleSourceHandle;
	TSharedPtr<IPropertyHandle> ThemePresetHandle;
	if (UClass* TargetClass = EditedTemplateObject.IsValid() ? EditedTemplateObject->GetClass() : nullptr)
	{
		if (FProperty* StyleProp = FindFProperty<FProperty>(TargetClass, TEXT("StyleSource")))
		{
			StyleSourceHandle = DetailBuilder.GetProperty(TEXT("StyleSource"), StyleProp->GetOwnerClass());
		}
		if (FProperty* PresetProp = FindFProperty<FProperty>(TargetClass, TEXT("ThemePreset")))
		{
			ThemePresetHandle = DetailBuilder.GetProperty(TEXT("ThemePreset"), PresetProp->GetOwnerClass());
		}
	}

	if (StyleSourceHandle.IsValid() && StyleSourceHandle->IsValidHandle())
	{
		// Snapshot active Theme values right before StyleSource changes so switching to CustomLocal preserves all current settings
		StyleSourceHandle->SetOnPropertyValuePreChange(FSimpleDelegate::CreateLambda([TargetWeak = EditedTemplateObject]()
		{
			if (IUIAnimPlayableInterface* TemplateAnim = Cast<IUIAnimPlayableInterface>(TargetWeak.Get()))
			{
				TemplateAnim->CopyActiveThemeToLocal();
			}
			for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get()))
			{
				if (IUIAnimPlayableInterface* LiveAnim = Cast<IUIAnimPlayableInterface>(Obj))
				{
					LiveAnim->CopyActiveThemeToLocal();
				}
			}
		}));

		DetailBuilder.HideProperty(StyleSourceHandle);

		AnimCategory.AddCustomRow(LOCTEXT("ThemeActionsFilter", "Active Theme Style Source Preset Open"))
		.NameContent()
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ThemeActionsLabel", "Active Theme"))
			.ToolTipText(LOCTEXT("ThemeActionsTip", "Choose where this widget inherits defaults from. Switching to Custom (Local Override) keeps all current Theme values so you can tweak individual fields."))
			.Font(IDetailLayoutBuilder::GetDetailFont())
		]
		.ValueContent()
		.MinDesiredWidth(280.0f)
		[
			SNew(SHorizontalBox)

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0.0f, 0.0f, 6.0f, 0.0f)
			[
				StyleSourceHandle->CreatePropertyValueWidget()
			]

			+ SHorizontalBox::Slot()
			.FillWidth(1.0f)
			.VAlign(VAlign_Center)
			.Padding(0.0f, 0.0f, 6.0f, 0.0f)
			[
				SNew(STextBlock)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.Text_Lambda([TargetWeak = EditedTemplateObject]()
				{
					if (const IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(TargetWeak.Get()))
					{
						if (const UUIAnimThemeDataAsset* Theme = Anim->GetResolvedThemeAsset())
						{
							return FText::FromString(Theme->GetName());
						}
					}
					return LOCTEXT("NoThemeActive", "Local");
				})
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SButton)
				.Text(LOCTEXT("OpenThemeBtn", "Open"))
				.ToolTipText(LOCTEXT("OpenThemeTip", "Open the active Theme DataAsset in the Asset Editor to edit global defaults live."))
				.IsEnabled_Lambda([TargetWeak = EditedTemplateObject]()
				{
					if (const IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(TargetWeak.Get()))
					{
						return IsValid(Anim->GetResolvedThemeAsset());
					}
					return false;
				})
				.OnClicked_Lambda([TargetWeak = EditedTemplateObject]()
				{
					if (const IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(TargetWeak.Get()))
					{
						if (UUIAnimThemeDataAsset* Theme = Anim->GetResolvedThemeAsset())
						{
							if (GEditor)
							{
								if (UAssetEditorSubsystem* AssetEditor = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>())
								{
									AssetEditor->OpenEditorForAsset(Theme);
								}
							}
						}
					}
					return FReply::Handled();
				})
			]
		];

		if (ThemePresetHandle.IsValid() && ThemePresetHandle->IsValidHandle())
		{
			AnimCategory.AddProperty(ThemePresetHandle);
		}
	}

	// Continuous Simulation widgets (e.g. AnimStarNetworkWidget) use Play / Pause / Reseed + Speed instead of [0..1] Timeline Scrub
	bool bIsContinuousSim = false;
	if (const IUIAnimPlayableInterface* TargetAnim = Cast<IUIAnimPlayableInterface>(EditedTemplateObject.Get()))
	{
		bIsContinuousSim = (TargetAnim->GetAnimMode() == EUIAnimMode::ContinuousSimulation);
	}

	if (bIsContinuousSim)
	{
		AnimCategory.AddCustomRow(LOCTEXT("SimControlsFilter", "Simulation Play Pause Reseed"))
		.NameContent()
		[
			SNew(STextBlock)
			.Text(LOCTEXT("SimControlsLabel", "Simulation Preview"))
			.ToolTipText(LOCTEXT("SimControlsTip", "Control live continuous simulation playback directly in the UMG Designer."))
			.Font(IDetailLayoutBuilder::GetDetailFont())
		]
		.ValueContent()
		.MinDesiredWidth(260.0f)
		[
			SNew(SHorizontalBox)

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 4.0f, 0.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("SimPlayBtn", "▶ Play"))
				.OnClicked_Lambda([TargetWeak = EditedTemplateObject]()
				{
					for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get()))
					{
						if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
						{
							if (FUIAnimSimulationController* Ctrl = Anim->GetSimulationController())
							{
								Ctrl->Start(*Anim);
							}
						}
					}
					return FReply::Handled();
				})
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(2.0f, 0.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("SimPauseBtn", "❚❚ Pause"))
				.OnClicked_Lambda([TargetWeak = EditedTemplateObject]()
				{
					for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get()))
					{
						if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
						{
							if (FUIAnimSimulationController* Ctrl = Anim->GetSimulationController())
							{
								Ctrl->Pause(*Anim);
							}
						}
					}
					return FReply::Handled();
				})
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(4.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("SimReseedBtn", "↻ Reseed"))
				.ToolTipText(LOCTEXT("SimReseedTip", "Respawn all star nodes with a fresh random seed."))
				.OnClicked_Lambda([TargetWeak = EditedTemplateObject]()
				{
					const int32 SharedSeed = FMath::RandRange(1, 999999);
					for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get()))
					{
						if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
						{
							Anim->ResetSimulation(SharedSeed);
						}
					}
					return FReply::Handled();
				})
			]
		];

		AnimCategory.AddCustomRow(LOCTEXT("SimSpeedFilter", "Simulation Speed"))
		.NameContent()
		[
			SNew(STextBlock)
			.Text(LOCTEXT("SimSpeedLabel", "Preview Speed"))
			.ToolTipText(LOCTEXT("SimSpeedTip", "Live speed multiplier for Designer preview (0.0x = frozen, 1.0x = normal, 3.0x = fast)."))
			.Font(IDetailLayoutBuilder::GetDetailFont())
		]
		.ValueContent()
		.MinDesiredWidth(220.0f)
		[
			SNew(SSlider)
			.MinValue(0.0f)
			.MaxValue(3.0f)
			.Value_Lambda([TargetWeak = EditedTemplateObject]()
			{
				TArray<UObject*> Live = FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get());
				if (Live.Num() > 0)
				{
					if (const IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Live[0]))
					{
						if (const FUIAnimSimulationController* Ctrl = Anim->GetSimulationController())
						{
							return Ctrl->SimulationSpeed;
						}
					}
				}
				return 1.0f;
			})
			.OnValueChanged_Lambda([TargetWeak = EditedTemplateObject](float NewSpeed)
			{
				for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get()))
				{
					if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
					{
						if (FUIAnimSimulationController* Ctrl = Anim->GetSimulationController())
						{
							Ctrl->SimulationSpeed = NewSpeed;
						}
					}
				}
			})
		];

		return;
	}

	TSharedRef<SHorizontalBox> TransportBox = SNew(SHorizontalBox)

		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(0.0f, 0.0f, 2.0f, 0.0f)
		[
			SNew(SButton)
			.Text(LOCTEXT("RevIcon", "◀"))
			.ToolTipText(LOCTEXT("RevTip", "Quick Hover Preview: Play Reverse toward Default state."))
			.OnClicked_Lambda([TargetWeak = EditedTemplateObject]()
			{
				for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get()))
				{
					if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
					{
						Anim->GetAnimEngine().InitializeForOwner(*Anim);
						Anim->GetAnimEngine().Play(*Anim, EUIAnimDirection::Reverse, false, false);
					}
				}
				return FReply::Handled();
			})
		]

		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(2.0f, 0.0f)
		[
			SNew(SButton)
			.Text(LOCTEXT("PlayIcon", "▶"))
			.ToolTipText(LOCTEXT("PlayTip", "Quick Hover Preview: Play Forward using this widget's Hover Looping & Hover Ping-Pong settings."))
			.OnClicked_Lambda([TargetWeak = EditedTemplateObject]()
			{
				for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get()))
				{
					if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
					{
						Anim->GetAnimEngine().InitializeForOwner(*Anim);
						Anim->GetAnimEngine().Play(*Anim, EUIAnimDirection::Forward, Anim->GetAnimBaseConfig().bHoverLooping, Anim->GetAnimBaseConfig().bHoverPingPong);
					}
				}
				return FReply::Handled();
			})
		]

		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(2.0f, 0.0f)
		[
			SNew(SButton)
			.Text(LOCTEXT("PauseIcon", "❚❚"))
			.ToolTipText(LOCTEXT("PauseTip", "Pause preview playback at the current position."))
			.OnClicked_Lambda([TargetWeak = EditedTemplateObject]()
			{
				for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get()))
				{
					if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
					{
						Anim->GetAnimEngine().Pause(*Anim);
					}
				}
				return FReply::Handled();
			})
		]

		+ SHorizontalBox::Slot()
		.AutoWidth()
		.Padding(2.0f, 0.0f)
		[
			SNew(SButton)
			.Text(LOCTEXT("StopIcon", "■"))
			.ToolTipText(LOCTEXT("StopTip", "Stop preview and reset widget to Default (0.0) state."))
			.OnClicked_Lambda([TargetWeak = EditedTemplateObject]()
			{
				for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get()))
				{
					if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
					{
						Anim->GetAnimEngine().SnapToState(*Anim, EUIAnimDirection::Reverse);
					}
				}
				return FReply::Handled();
			})
		];

	TSharedRef<SSlider> ScrubberSlider = SNew(SSlider)
		.ToolTipText(LOCTEXT("ScrubTip", "Scrub through the animation timeline (0.0 = Default, 1.0 = Animated)."))
		.Value_Lambda([TargetWeak = EditedTemplateObject]()
		{
			TArray<UObject*> Live = FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get());
			if (Live.Num() > 0)
			{
				if (const IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Live[0]))
				{
					return Anim->GetAnimEngine().LogicalTimelinePos;
				}
			}
			return 0.0f;
		})
		.OnValueChanged_Lambda([TargetWeak = EditedTemplateObject](float NewPos)
		{
			for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetWeak.Get()))
			{
				if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
				{
					Anim->GetAnimEngine().ScrubToLogicalPosition(*Anim, NewPos);
				}
			}
		});

	if (bIsInsideAnimatorTab)
	{
		AnimCategory.AddCustomRow(LOCTEXT("HoverPreviewExpanderFilter", "Hover Quick Preview"))
		.WholeRowContent()
		[
			SNew(SExpandableArea)
			.InitiallyCollapsed(true)
			.AreaTitle(LOCTEXT("HoverPreviewTitle", "Hover Config Quick-Preview"))
			.ToolTipText(LOCTEXT("HoverPreviewAreaTip", "Optional quick-test controls that play using the widget's Hover Looping / Hover Ping-Pong settings instead of the Animator's bottom deck."))
			.Padding(FMargin(6.0f, 4.0f))
			.BodyContent()
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 2.0f, 0.0f, 4.0f)
				[
					TransportBox
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					ScrubberSlider
				]
			]
		];
	}
	else
	{
		TransportBox->AddSlot()
			.AutoWidth()
			.Padding(8.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("OpenAnimatorBtn", "Open Animator"))
				.ToolTipText(LOCTEXT("OpenAnimatorTip", "Open the full Reactive UI Animator dockable tab with live curve preview and timeline controls."))
				.OnClicked_Lambda([TargetWeak = EditedTemplateObject]()
				{
					FReactiveUIAnimEditorModule::OpenAnimatorTabForObject(TargetWeak.Get());
					return FReply::Handled();
				})
			];

		AnimCategory.AddCustomRow(LOCTEXT("PreviewControlsFilter", "Preview Play Pause Timeline"))
		.NameContent()
		[
			SNew(STextBlock)
			.Text(LOCTEXT("PreviewLabel", "Preview Playback"))
			.ToolTipText(LOCTEXT("PreviewRowTip", "Quick-test this widget's animation directly in the UMG Designer using its Hover settings."))
			.Font(IDetailLayoutBuilder::GetDetailFont())
		]
		.ValueContent()
		.MinDesiredWidth(260.0f)
		[
			TransportBox
		];

		AnimCategory.AddCustomRow(LOCTEXT("ScrubberFilter", "Timeline Scrubber"))
		.NameContent()
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ScrubberLabel", "Timeline Scrub"))
			.Font(IDetailLayoutBuilder::GetDetailFont())
		]
		.ValueContent()
		.MinDesiredWidth(220.0f)
		[
			ScrubberSlider
		];

		// Per-widget Designer Hover opt-in toggle (visible when DesignerHoverMode == OptInWidgetsOnly)
		AnimCategory.AddCustomRow(LOCTEXT("DesignerHoverOptInFilter", "Designer Hover Opt-In"))
		.Visibility(TAttribute<EVisibility>::CreateLambda([]()
		{
			const UReactiveUIAnimSettings* Settings = GetDefault<UReactiveUIAnimSettings>();
			return (Settings && Settings->DesignerHoverMode == EUIAnimDesignerHoverMode::OptInWidgetsOnly)
				? EVisibility::Visible
				: EVisibility::Collapsed;
		}))
		.NameContent()
		[
			SNew(STextBlock)
			.Text(LOCTEXT("DesignerHoverOptInLabel", "Enable Designer Hover"))
			.ToolTipText(LOCTEXT("DesignerHoverOptInTip", "Allows live mouse hover playback on this specific widget inside UMG Designer while Designer Hover Mode is set to Opt-In."))
			.Font(IDetailLayoutBuilder::GetDetailFont())
		]
		.ValueContent()
		[
			SNew(SCheckBox)
			.IsChecked_Lambda([TargetWeak = EditedTemplateObject]()
			{
				const UObject* Obj = TargetWeak.Get();
				return (Obj && FReactiveUIAnimEditorModule::IsWidgetOptedInForDesignerHover(Obj->GetFName()))
					? ECheckBoxState::Checked
					: ECheckBoxState::Unchecked;
			})
			.OnCheckStateChanged_Lambda([TargetWeak = EditedTemplateObject](ECheckBoxState NewState)
			{
				if (const UObject* Obj = TargetWeak.Get())
				{
					FReactiveUIAnimEditorModule::SetWidgetOptedInForDesignerHover(Obj->GetFName(), NewState == ECheckBoxState::Checked);
				}
			})
		];
	}
}

#undef LOCTEXT_NAMESPACE
