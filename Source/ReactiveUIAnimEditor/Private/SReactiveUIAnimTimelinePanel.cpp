// Copyright Epic Games, Inc. All Rights Reserved.

#include "SReactiveUIAnimTimelinePanel.h"
#include "ReactiveUIAnimEditorModule.h"
#include "UIAnimSettings.h"
#include "UIAnimSubsystem.h"
#include "Components/Widget.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "IDetailsView.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorDelegates.h"
#include "PropertyEditorModule.h"
#include "Rendering/DrawElements.h"
#include "Styling/AppStyle.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SReactiveUIAnimTimelinePanel"

const FName SReactiveUIAnimTimelinePanel::EmbeddedDetailsViewId(TEXT("ReactiveUIAnimPanelDetails"));

// =========================================================================================
// SReactiveCurveGraphWidget
// =========================================================================================

void SReactiveCurveGraphWidget::Construct(const FArguments& InArgs)
{
	TargetObjectAttr = InArgs._TargetObject;
}

int32 SReactiveCurveGraphWidget::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const float PadX = GraphPadX;
	const float PadY = GraphPadY;
	const float GraphW = FMath::Max(Size.X - PadX * 2.0f, 1.0f);
	const float GraphH = FMath::Max(Size.Y - PadY * 2.0f, 1.0f);

	FSlateDrawElement::MakeBox(
		OutDrawElements,
		LayerId,
		AllottedGeometry.ToPaintGeometry(),
		FAppStyle::GetBrush("Brushes.Recessed"),
		ESlateDrawEffect::None,
		FLinearColor(0.03f, 0.05f, 0.09f, 1.0f)
	);
	++LayerId;

	const FLinearColor GridColor(1.0f, 1.0f, 1.0f, 0.08f);
	for (int32 i = 0; i <= 4; ++i)
	{
		const float T = static_cast<float>(i) * 0.25f;
		const float Y = PadY + GraphH * (1.0f - T);
		const float X = PadX + GraphW * T;

		FSlateDrawElement::MakeLines(
			OutDrawElements,
			LayerId,
			AllottedGeometry.ToPaintGeometry(),
			TArray<FVector2D>{ FVector2D(PadX, Y), FVector2D(PadX + GraphW, Y) },
			ESlateDrawEffect::None,
			GridColor,
			true,
			1.0f
		);

		FSlateDrawElement::MakeLines(
			OutDrawElements,
			LayerId,
			AllottedGeometry.ToPaintGeometry(),
			TArray<FVector2D>{ FVector2D(X, PadY), FVector2D(X, PadY + GraphH) },
			ESlateDrawEffect::None,
			GridColor,
			true,
			1.0f
		);
	}
	++LayerId;

	UObject* TargetObj = TargetObjectAttr.Get().Get();
	const IUIAnimPlayableInterface* Anim = TargetObj ? Cast<IUIAnimPlayableInterface>(TargetObj) : nullptr;

	FUIAnimCurveLUT FallbackLUT;
	const FUIAnimCurveLUT& LUT = Anim ? Anim->GetAnimEngine().MasterCurveLUT : FallbackLUT;
	const float PlayheadU = Anim ? FMath::Clamp(Anim->GetAnimEngine().LogicalTimelinePos, 0.0f, 1.0f) : 0.0f;
	const float PlayheadAlpha = LUT.Sample(PlayheadU);

	TArray<FVector2D> CurvePoints;
	CurvePoints.Reserve(FUIAnimCurveLUT::NumSamples);
	for (int32 i = 0; i < FUIAnimCurveLUT::NumSamples; ++i)
	{
		const float U = static_cast<float>(i) / static_cast<float>(FUIAnimCurveLUT::NumSamples - 1);
		const float Val = FMath::Clamp(LUT.Samples[i], -0.25f, 1.25f);
		CurvePoints.Add(FVector2D(PadX + GraphW * U, PadY + GraphH * (1.0f - Val)));
	}

	FSlateDrawElement::MakeLines(
		OutDrawElements,
		LayerId,
		AllottedGeometry.ToPaintGeometry(),
		CurvePoints,
		ESlateDrawEffect::None,
		FLinearColor(0.02f, 0.71f, 0.83f, 1.0f),
		true,
		2.2f
	);
	++LayerId;

	const float PlayheadX = PadX + GraphW * PlayheadU;
	const float PlayheadY = PadY + GraphH * (1.0f - FMath::Clamp(PlayheadAlpha, -0.25f, 1.25f));
	FSlateDrawElement::MakeLines(
		OutDrawElements,
		LayerId,
		AllottedGeometry.ToPaintGeometry(),
		TArray<FVector2D>{ FVector2D(PlayheadX, PadY), FVector2D(PlayheadX, PadY + GraphH) },
		ESlateDrawEffect::None,
		FLinearColor(0.55f, 0.36f, 0.96f, 0.95f),
		true,
		1.8f
	);
	++LayerId;

	const FVector2f DotSize(8.0f, 8.0f);
	FSlateDrawElement::MakeBox(
		OutDrawElements,
		LayerId,
		AllottedGeometry.ToPaintGeometry(DotSize, FSlateLayoutTransform(FVector2f(PlayheadX - 4.0f, PlayheadY - 4.0f))),
		FAppStyle::GetBrush("WhiteBrush"),
		ESlateDrawEffect::None,
		FLinearColor(0.55f, 0.36f, 0.96f, 1.0f)
	);

	return LayerId + 1;
}

// =========================================================================================
// SReactiveUIAnimTimelinePanel
// =========================================================================================

void SReactiveUIAnimTimelinePanel::Construct(const FArguments& InArgs)
{
	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");

	FDetailsViewArgs DetailsArgs;
	DetailsArgs.bAllowSearch = false;
	DetailsArgs.bHideSelectionTip = true;
	DetailsArgs.bShowPropertyMatrixButton = false;
	DetailsArgs.bShowOptions = false;
	DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	DetailsArgs.ViewIdentifier = EmbeddedDetailsViewId;

	AnimDetailsView = PropertyModule.CreateDetailView(DetailsArgs);
	AnimDetailsView->SetIsPropertyVisibleDelegate(
		FIsPropertyVisible::CreateSP(this, &SReactiveUIAnimTimelinePanel::IsPropertyVisibleInAnimator)
	);

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
		.Padding(12.0f)
		[
			SNew(SVerticalBox)

			// --- Top Header: Active Widget Switcher (Left) + Designer Hover Mode Switcher (Right) ---
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 10.0f)
			[
				SNew(SHorizontalBox)

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("TargetPrefix", "Active Widget:"))
					.ColorAndOpacity(FSlateColor::UseSubduedForeground())
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SComboButton)
					.ToolTipText(LOCTEXT("WidgetPickerTip", "Select any Reactive UI Animation widget currently open in the UMG Designer."))
					.OnGetMenuContent(this, &SReactiveUIAnimTimelinePanel::BuildWidgetPickerMenu)
					.ButtonContent()
					[
						SNew(STextBlock)
						.Text(this, &SReactiveUIAnimTimelinePanel::GetTargetLabelText)
						.Font(FAppStyle::GetFontStyle("BoldFont"))
					]
				]

				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				[
					SNew(SSpacer)
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("HoverModePrefix", "Designer Hover:"))
					.ColorAndOpacity(FSlateColor::UseSubduedForeground())
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SComboButton)
					.ToolTipText(LOCTEXT("HoverModeTip", "Controls whether hovering over widgets directly in UMG Designer plays their hover animations without launching PIE. Also configurable in Project Settings -> Plugins -> Reactive UI Animation."))
					.OnGetMenuContent(this, &SReactiveUIAnimTimelinePanel::BuildDesignerHoverModeMenu)
					.ButtonContent()
					[
						SNew(STextBlock)
						.Text(this, &SReactiveUIAnimTimelinePanel::GetDesignerHoverModeLabel)
					]
				]
			]

			// --- Middle Workspace: Curve Graph + Numeric Readout (Left) | Filtered Anim Config Details (Right) ---
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SNew(SSplitter)
				.Orientation(Orient_Horizontal)

				+ SSplitter::Slot()
				.Value(0.55f)
				[
					SNew(SVerticalBox)

					+ SVerticalBox::Slot()
					.FillHeight(1.0f)
					.Padding(0.0f, 0.0f, 10.0f, 6.0f)
					[
						SNew(SReactiveCurveGraphWidget)
						.TargetObject(this, &SReactiveUIAnimTimelinePanel::GetPrimaryLiveObject)
					]

					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					.Padding(0.0f, 2.0f, 10.0f, 4.0f)
					[
						SNew(STextBlock)
						.Text(this, &SReactiveUIAnimTimelinePanel::GetStatusReadoutText)
						.Font(FAppStyle::GetFontStyle("BoldFont"))
						.ColorAndOpacity(FSlateColor(FLinearColor(0.25f, 0.82f, 0.94f, 1.0f)))
						.ToolTipText(LOCTEXT("ReadoutTip", "Current playback time, normalized logical position (0..1), and evaluated curve Alpha."))
					]
				]

				+ SSplitter::Slot()
				.Value(0.45f)
				[
					SNew(SBox)
					.Padding(FMargin(6.0f, 0.0f, 0.0f, 0.0f))
					[
						AnimDetailsView.ToSharedRef()
					]
				]
			]

			// --- Airy Visual Divider ---
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 8.0f, 0.0f, 8.0f)
			[
				SNew(SSeparator)
				.Orientation(Orient_Horizontal)
				.Thickness(1.5f)
				.SeparatorImage(FAppStyle::GetBrush("WhiteBrush"))
				.ColorAndOpacity(FLinearColor(0.05f, 0.55f, 0.72f, 0.35f))
			]

			// --- Bottom Transport Control Deck ---
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::GetBrush("Brushes.Panel"))
				.Padding(FMargin(10.0f, 10.0f, 10.0f, 10.0f))
				[
					SNew(SHorizontalBox)

					+ SHorizontalBox::Slot()
					.FillWidth(0.55f)
					.Padding(0.0f, 0.0f, 10.0f, 0.0f)
					[
						SNew(SVerticalBox)

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(SReactiveCurveGraphWidget::GraphPadX, 0.0f, SReactiveCurveGraphWidget::GraphPadX, 8.0f)
						[
							SNew(SSlider)
							.ToolTipText(LOCTEXT("TimelineScrubTip", "Drag to scrub through the animation timeline manually. Position aligns 1:1 with the playhead on the curve graph above."))
							.Value(this, &SReactiveUIAnimTimelinePanel::GetScrubValue)
							.OnValueChanged(this, &SReactiveUIAnimTimelinePanel::OnScrubValueChanged)
						]

						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						[
							SNew(SHorizontalBox)

							+ SHorizontalBox::Slot()
							.AutoWidth()
							.Padding(4.0f, 0.0f)
							[
								SNew(SButton)
								.ContentPadding(FMargin(14.0f, 5.0f))
								.Text(LOCTEXT("ReverseBtn", "◀"))
								.ToolTipText(LOCTEXT("ReverseTip", "Play Reverse (toward Default state) using the Animator's Loop & Ping-Pong options."))
								.OnClicked(this, &SReactiveUIAnimTimelinePanel::OnPlayReverseClicked)
							]

							+ SHorizontalBox::Slot()
							.AutoWidth()
							.Padding(4.0f, 0.0f)
							[
								SNew(SButton)
								.ContentPadding(FMargin(14.0f, 5.0f))
								.Text(LOCTEXT("PauseBtn", "❚❚"))
								.ToolTipText(LOCTEXT("PauseTip", "Pause playback at the exact current timeline position without resetting."))
								.OnClicked(this, &SReactiveUIAnimTimelinePanel::OnPauseClicked)
							]

							+ SHorizontalBox::Slot()
							.AutoWidth()
							.Padding(4.0f, 0.0f)
							[
								SNew(SButton)
								.ContentPadding(FMargin(14.0f, 5.0f))
								.Text(LOCTEXT("PlayBtn", "▶"))
								.ToolTipText(LOCTEXT("PlayTip", "Play Forward (toward Animated state) using the Animator's Loop & Ping-Pong options."))
								.OnClicked(this, &SReactiveUIAnimTimelinePanel::OnPlayForwardClicked)
							]

							+ SHorizontalBox::Slot()
							.AutoWidth()
							.Padding(4.0f, 0.0f)
							[
								SNew(SButton)
								.ContentPadding(FMargin(14.0f, 5.0f))
								.Text(LOCTEXT("StopBtn", "■"))
								.ToolTipText(LOCTEXT("StopTip", "Stop playback and snap the widget back to its Default (0.0) state."))
								.OnClicked(this, &SReactiveUIAnimTimelinePanel::OnStopResetClicked)
							]
						]
					]

					+ SHorizontalBox::Slot()
					.FillWidth(0.45f)
					.VAlign(VAlign_Center)
					.Padding(16.0f, 0.0f, 4.0f, 0.0f)
					[
						SNew(SVerticalBox)

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.0f, 0.0f, 0.0f, 6.0f)
						[
							SNew(SCheckBox)
							.ToolTipText(LOCTEXT("LoopTip", "Preview Option: Continuously repeats playback. Takes effect immediately even while an animation is already playing."))
							.IsChecked_Lambda([this]() { return bPreviewLoop ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
							.OnCheckStateChanged(this, &SReactiveUIAnimTimelinePanel::OnLoopToggleChanged)
							[
								SNew(STextBlock)
								.Text(LOCTEXT("LoopChk", "Loop Preview"))
								.Margin(FMargin(4.0f, 0.0f, 0.0f, 0.0f))
							]
						]

						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(SCheckBox)
							.ToolTipText(LOCTEXT("PingPongTip", "Preview Option: Automatically reverses direction at the end of a pass. Takes effect immediately even while an animation is already playing."))
							.IsChecked_Lambda([this]() { return bPreviewPingPong ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
							.OnCheckStateChanged(this, &SReactiveUIAnimTimelinePanel::OnPingPongToggleChanged)
							[
								SNew(STextBlock)
								.Text(LOCTEXT("PingPongChk", "Ping-Pong Preview"))
								.Margin(FMargin(4.0f, 0.0f, 0.0f, 0.0f))
							]
						]
					]
				]
			]
		]
	];
}

TSharedRef<SWidget> SReactiveUIAnimTimelinePanel::BuildWidgetPickerMenu()
{
	FMenuBuilder MenuBuilder(true, nullptr);

	int32 FoundCount = 0;
	TSet<FName> AddedNames;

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
		if (AddedNames.Contains(Candidate->GetFName()))
		{
			continue;
		}

		AddedNames.Add(Candidate->GetFName());
		++FoundCount;

		TWeakObjectPtr<UObject> CandidateWeak = Candidate;
		MenuBuilder.AddMenuEntry(
			FText::FromName(Candidate->GetFName()),
			FText::Format(LOCTEXT("SelectWidgetTip", "Inspect and preview {0} ({1})"), FText::FromName(Candidate->GetFName()), FText::FromString(Candidate->GetClass()->GetName())),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateLambda([this, CandidateWeak]()
			{
				if (UObject* Obj = CandidateWeak.Get())
				{
					SetTargetObject(Obj);
				}
			}))
		);
	}

	if (FoundCount == 0)
	{
		MenuBuilder.AddWidget(
			SNew(SBox)
			.Padding(FMargin(10.0f, 6.0f))
			[
				SNew(STextBlock)
				.Text(LOCTEXT("NoDesignerWidgets", "No open Reactive UI widgets found in UMG Designer"))
				.ColorAndOpacity(FSlateColor::UseSubduedForeground())
			],
			FText::GetEmpty()
		);
	}

	return MenuBuilder.MakeWidget();
}

TSharedRef<SWidget> SReactiveUIAnimTimelinePanel::BuildDesignerHoverModeMenu()
{
	FMenuBuilder MenuBuilder(true, nullptr);

	auto AddModeEntry = [&MenuBuilder](EUIAnimDesignerHoverMode Mode, const FText& Label, const FText& Tip)
	{
		MenuBuilder.AddMenuEntry(
			Label,
			Tip,
			FSlateIcon(),
			FUIAction(
				FExecuteAction::CreateLambda([Mode]()
				{
					if (UReactiveUIAnimSettings* MutableSettings = GetMutableDefault<UReactiveUIAnimSettings>())
					{
						MutableSettings->DesignerHoverMode = Mode;
						MutableSettings->SaveConfig();
					}
				}),
				FCanExecuteAction(),
				FIsActionChecked::CreateLambda([Mode]()
				{
					const UReactiveUIAnimSettings* Settings = GetDefault<UReactiveUIAnimSettings>();
					return Settings && Settings->DesignerHoverMode == Mode;
				})
			),
			NAME_None,
			EUserInterfaceActionType::RadioButton
		);
	};

	AddModeEntry(EUIAnimDesignerHoverMode::Disabled, LOCTEXT("ModeDisabled", "Disabled"), LOCTEXT("ModeDisabledTip", "Hover animations do not trigger in UMG Designer."));
	AddModeEntry(EUIAnimDesignerHoverMode::OptInWidgetsOnly, LOCTEXT("ModeOptIn", "Selected (Opt-In)"), LOCTEXT("ModeOptInTip", "Hover triggers only on widgets with 'Designer Hover' enabled in Details."));
	AddModeEntry(EUIAnimDesignerHoverMode::AllWidgets, LOCTEXT("ModeAll", "All Widgets"), LOCTEXT("ModeAllTip", "Hover triggers live on every Reactive UI widget in UMG Designer."));

	return MenuBuilder.MakeWidget();
}

FText SReactiveUIAnimTimelinePanel::GetDesignerHoverModeLabel() const
{
	const UReactiveUIAnimSettings* Settings = GetDefault<UReactiveUIAnimSettings>();
	const EUIAnimDesignerHoverMode Mode = Settings ? Settings->DesignerHoverMode : EUIAnimDesignerHoverMode::Disabled;

	switch (Mode)
	{
	case EUIAnimDesignerHoverMode::OptInWidgetsOnly:
		return LOCTEXT("HoverModeOptInShort", "Opt-In Only");
	case EUIAnimDesignerHoverMode::AllWidgets:
		return LOCTEXT("HoverModeAllShort", "All Widgets");
	default:
		return LOCTEXT("HoverModeOffShort", "Off");
	}
}

void SReactiveUIAnimTimelinePanel::SetTargetObject(UObject* InTargetObject)
{
	TargetTemplateObject = InTargetObject;
	bStartedPlaybackFromAnimator = false;

	if (AnimDetailsView.IsValid())
	{
		AnimDetailsView->SetObject(InTargetObject);
	}

	// Sync Animator checkboxes seamlessly with either the currently running animation or Hover config
	if (const IUIAnimPlayableInterface* LiveAnim = GetPrimaryLiveAnim())
	{
		if (LiveAnim->GetAnimEngine().bIsAnimPlaying)
		{
			bPreviewLoop = LiveAnim->GetAnimEngine().bIsLooping;
			bPreviewPingPong = LiveAnim->GetAnimEngine().bIsPingPong;
		}
		else
		{
			const UReactiveUIAnimSettings* Settings = GetDefault<UReactiveUIAnimSettings>();
			const bool bShouldSyncFromHover = Settings ? Settings->bSyncAnimatorTogglesFromHoverConfig : true;

			if (bShouldSyncFromHover && LiveAnim->GetAnimBaseConfig().bIsHoverAnim)
			{
				bPreviewLoop = LiveAnim->GetAnimBaseConfig().bHoverLooping;
				bPreviewPingPong = LiveAnim->GetAnimBaseConfig().bHoverPingPong;
			}
			else
			{
				bPreviewLoop = false;
				bPreviewPingPong = false;
			}
		}
	}
}

void SReactiveUIAnimTimelinePanel::HandleTabClosed()
{
	const UReactiveUIAnimSettings* Settings = GetDefault<UReactiveUIAnimSettings>();
	const bool bStopOnClose = Settings ? Settings->bStopAnimationOnAnimatorClose : true;
	const bool bResetOnClose = Settings ? Settings->bResetToDefaultOnAnimatorClose : true;

	if (bStopOnClose && bStartedPlaybackFromAnimator && TargetTemplateObject.IsValid())
	{
		for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetTemplateObject.Get()))
		{
			if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
			{
				if (bResetOnClose)
				{
					Anim->GetAnimEngine().SnapToState(*Anim, EUIAnimDirection::Reverse);
				}
				else
				{
					Anim->GetAnimEngine().Pause(*Anim);
				}
			}
		}
	}

	bStartedPlaybackFromAnimator = false;
}

TWeakObjectPtr<UObject> SReactiveUIAnimTimelinePanel::GetPrimaryLiveObject() const
{
	if (!TargetTemplateObject.IsValid())
	{
		return nullptr;
	}

	TArray<UObject*> LiveInstances = FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetTemplateObject.Get());
	return LiveInstances.Num() > 0 ? LiveInstances[0] : TargetTemplateObject.Get();
}

IUIAnimPlayableInterface* SReactiveUIAnimTimelinePanel::GetPrimaryLiveAnim() const
{
	UObject* LiveObj = GetPrimaryLiveObject().Get();
	return LiveObj ? Cast<IUIAnimPlayableInterface>(LiveObj) : nullptr;
}

FReply SReactiveUIAnimTimelinePanel::OnPlayForwardClicked()
{
	bStartedPlaybackFromAnimator = true;
	for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetTemplateObject.Get()))
	{
		if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
		{
			Anim->GetAnimEngine().InitializeForOwner(*Anim);
			Anim->GetAnimEngine().Play(*Anim, EUIAnimDirection::Forward, bPreviewLoop, bPreviewPingPong);
		}
	}
	return FReply::Handled();
}

FReply SReactiveUIAnimTimelinePanel::OnPlayReverseClicked()
{
	bStartedPlaybackFromAnimator = true;
	for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetTemplateObject.Get()))
	{
		if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
		{
			Anim->GetAnimEngine().InitializeForOwner(*Anim);
			Anim->GetAnimEngine().Play(*Anim, EUIAnimDirection::Reverse, bPreviewLoop, bPreviewPingPong);
		}
	}
	return FReply::Handled();
}

FReply SReactiveUIAnimTimelinePanel::OnPauseClicked()
{
	for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetTemplateObject.Get()))
	{
		if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
		{
			Anim->GetAnimEngine().Pause(*Anim);
		}
	}
	return FReply::Handled();
}

FReply SReactiveUIAnimTimelinePanel::OnStopResetClicked()
{
	bStartedPlaybackFromAnimator = false;
	for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetTemplateObject.Get()))
	{
		if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
		{
			Anim->GetAnimEngine().SnapToState(*Anim, EUIAnimDirection::Reverse);
		}
	}
	return FReply::Handled();
}

void SReactiveUIAnimTimelinePanel::OnLoopToggleChanged(ECheckBoxState NewState)
{
	bPreviewLoop = (NewState == ECheckBoxState::Checked);

	// HotSwap loop flag immediately on any currently playing instance
	for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetTemplateObject.Get()))
	{
		if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
		{
			if (Anim->GetAnimEngine().bIsAnimPlaying)
			{
				Anim->GetAnimEngine().bIsLooping = bPreviewLoop;
			}
		}
	}
}

void SReactiveUIAnimTimelinePanel::OnPingPongToggleChanged(ECheckBoxState NewState)
{
	bPreviewPingPong = (NewState == ECheckBoxState::Checked);

	// HotSwap ping-pong flag immediately on any currently playing instance
	for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetTemplateObject.Get()))
	{
		if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
		{
			if (Anim->GetAnimEngine().bIsAnimPlaying)
			{
				Anim->GetAnimEngine().bIsPingPong = bPreviewPingPong;
			}
		}
	}
}

void SReactiveUIAnimTimelinePanel::OnScrubValueChanged(float NewPos)
{
	for (UObject* Obj : FReactiveUIAnimEditorModule::FindLiveDesignTimeInstances(TargetTemplateObject.Get()))
	{
		if (IUIAnimPlayableInterface* Anim = Cast<IUIAnimPlayableInterface>(Obj))
		{
			Anim->GetAnimEngine().ScrubToLogicalPosition(*Anim, NewPos);
		}
	}
}

float SReactiveUIAnimTimelinePanel::GetScrubValue() const
{
	if (const IUIAnimPlayableInterface* Anim = GetPrimaryLiveAnim())
	{
		return Anim->GetAnimEngine().LogicalTimelinePos;
	}
	return 0.0f;
}

FText SReactiveUIAnimTimelinePanel::GetTargetLabelText() const
{
	if (UObject* Target = TargetTemplateObject.Get())
	{
		return FText::FromName(Target->GetFName());
	}
	return LOCTEXT("NoTarget", "Select Widget...");
}

FText SReactiveUIAnimTimelinePanel::GetStatusReadoutText() const
{
	if (const IUIAnimPlayableInterface* Anim = GetPrimaryLiveAnim())
	{
		const float Duration = FMath::Max(Anim->GetAnimBaseConfig().AnimDuration, 0.001f);
		const float Pos = Anim->GetAnimEngine().LogicalTimelinePos;
		const float CurrentSec = Pos * Duration;
		const float Alpha = Anim->GetAnimEngine().MasterCurveLUT.Sample(Pos);

		return FText::FromString(FString::Printf(TEXT("%.2fs / %.2fs   •   Pos: %.2f   •   Alpha: %.2f"), CurrentSec, Duration, Pos, Alpha));
	}
	return LOCTEXT("IdleReadout", "0.00s / 0.00s   •   Pos: 0.00   •   Alpha: 0.00");
}

bool SReactiveUIAnimTimelinePanel::IsPropertyVisibleInAnimator(const FPropertyAndParent& PropertyAndParent) const
{
	const FString Category = PropertyAndParent.Property.GetMetaData(TEXT("Category"));
	return Category.StartsWith(TEXT("Anim Config"))
		|| Category.StartsWith(TEXT("Animated"))
		|| Category.StartsWith(TEXT("Static Style"))
		|| Category.StartsWith(TEXT("Anim Base"))
		|| Category.StartsWith(TEXT("Anim Value"))
		|| Category.StartsWith(TEXT("Material Effect"))
		|| Category.StartsWith(TEXT("Transition"))
		|| Category.StartsWith(TEXT("Button"))
		|| Category.StartsWith(TEXT("Dropdown"))
		|| Category.StartsWith(TEXT("Modal"));
}

#undef LOCTEXT_NAMESPACE
