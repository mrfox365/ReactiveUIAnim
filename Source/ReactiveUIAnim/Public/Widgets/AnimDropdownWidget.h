// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ContentWidget.h"
#include "Animations/UIAnimBorderWidget.h"

class UUIAnimThemeDataAsset;
#include "Fonts/SlateFontInfo.h"
#include "Framework/Text/TextLayout.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "AnimDropdownWidget.generated.h"

class SBorder;
class SBox;
class SButton;
class SImage;
class STextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAnimDropdownStateChangedSignature, bool, bIsOpen);

/**
 * Configuration for UAnimDropdownWidget (collapsible accordion / dropdown container).
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FAnimDropdownConfig
{
	GENERATED_BODY()

	/** Title text displayed on the clickable dropdown header. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Header")
	FText HeaderText = FText::FromString(TEXT("Dropdown Section"));

	/** Animated header background & outline style (Default = Closed, Animated = Open). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Header")
	FUIAnimBorderVisualConfig HeaderStyle{
		FUIAnimLinearColor(FLinearColor(0.06f, 0.14f, 0.34f, 1.0f), FLinearColor(0.09f, 0.24f, 0.54f, 1.0f)),
		FUIAnimLinearColor(FLinearColor(0.18f, 0.38f, 0.72f, 1.0f), FLinearColor(0.25f, 0.65f, 0.95f, 1.0f)),
		2.0f,
		FVector4(8.0f, 8.0f, 8.0f, 8.0f),
		true
	};

	/** Padding inside the clickable header bar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Header")
	FMargin HeaderPadding = FMargin(14.0f, 8.0f);

	/** Full font configuration for the header title (Font Family, Typeface, Size, Letter Spacing, Outline). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Text Style")
	FSlateFontInfo HeaderFont;

	/** Animated color for header text (and arrow icon if bTintArrowWithHeaderColor is true). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Text Style")
	FUIAnimLinearColor HeaderTextColor{ FLinearColor(0.88f, 0.92f, 1.0f, 1.0f), FLinearColor::White };

	/** Text drop shadow offset in pixels. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Text Style")
	FVector2D HeaderTextShadowOffset = FVector2D::ZeroVector;

	/** Text drop shadow color and opacity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Text Style")
	FLinearColor HeaderTextShadowColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.5f);

	/** Horizontal alignment / justification of the header text. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Text Style")
	TEnumAsByte<ETextJustify::Type> HeaderTextJustification = ETextJustify::Left;

	/** Optional casing transformation (None, ToLower, ToUpper). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Text Style")
	ETextTransformPolicy HeaderTextTransformPolicy = ETextTransformPolicy::None;

	/** Whether long header titles automatically wrap onto multiple lines. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Text Style")
	bool bAutoWrapHeaderText = false;

	/** Custom arrow icon brush (defaults to bundled /ReactiveUIAnim/UI/Arrow texture). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Arrow")
	FSlateBrush ArrowBrush;

	/** When true, smoothly tints the arrow icon with HeaderTextColor & DisabledHeaderTextColor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Arrow")
	bool bTintArrowWithHeaderColor = true;

	/** Padding around the arrow icon inside the header bar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Arrow")
	FMargin ArrowPadding = FMargin(8.0f, 0.0f, 0.0f, 0.0f);

	/** Rotation angle (in degrees) of the arrow icon when Closed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Arrow")
	float ArrowClosedAngle = 0.0f;

	/** Rotation angle (in degrees) of the arrow icon when Open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Arrow")
	float ArrowOpenAngle = 180.0f;

	/** Disabled header fill color (used automatically when the dropdown has no child content or is disabled). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Disabled State")
	FLinearColor DisabledHeaderColor = FLinearColor(0.12f, 0.14f, 0.18f, 0.65f);

	/** Disabled header outline color. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Disabled State")
	FLinearColor DisabledHeaderOutlineColor = FLinearColor(0.22f, 0.25f, 0.30f, 0.65f);

	/** Disabled header text & arrow color. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Disabled State")
	FLinearColor DisabledHeaderTextColor = FLinearColor(0.55f, 0.58f, 0.62f, 0.65f);

	/** Vertical spacing in pixels between the header button and the expanded body panel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Body", meta = (ClampMin = "0.0"))
	float HeaderBodySpacing = 5.0f;

	/** Corner rounding radii for the body background (all 4 corners rounded by default). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Body")
	FVector4 BodyCornerRadii = FVector4(8.0f, 8.0f, 8.0f, 8.0f);

	/** Background tint behind the expanded body content. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Body")
	FLinearColor BodyBackgroundColor = FLinearColor(0.03f, 0.05f, 0.10f, 0.85f);

	/** Padding around the child widget inside the collapsible body. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Body")
	FMargin BodyPadding = FMargin(10.0f, 8.0f);

	/** If > 0, overrides the automatically measured child desired height when expanded. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Behavior", meta = (ClampMin = "0.0"))
	float ExplicitExpandedHeight = 0.0f;

	/** Whether the dropdown starts open at runtime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Behavior")
	bool bStartOpen = false;

	/** Preview state in UMG Designer (Open lets you edit nested child widgets easily). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dropdown|Behavior")
	bool bDesignTimeOpen = true;
};

/**
 * Collapsible animated dropdown container derived directly from UContentWidget.
 * Supports custom arrow icon brush (defaulting to bundled Arrow texture), full header text styling,
 * and automatic collapse + animated Disabled state when empty.
 */
UCLASS(Blueprintable, BlueprintType, meta = (DisplayName = "Anim Dropdown"))
class REACTIVEUIANIM_API UAnimDropdownWidget : public UContentWidget, public IUIAnimPlayableInterface
{
	GENERATED_BODY()

public:
	UAnimDropdownWidget(const FObjectInitializer& ObjectInitializer);

	//~ Begin UWidget / UPanelWidget / UObject Interface
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void BeginDestroy() override;
	virtual void OnSlotAdded(UPanelSlot* InSlot) override;
	virtual void OnSlotRemoved(UPanelSlot* InSlot) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	//~ End UWidget / UPanelWidget / UObject Interface

	//~ Begin IUIAnimPlayableInterface
	virtual FUIAnimEngine& GetAnimEngine() override { return AnimEngine; }
	virtual const FUIAnimEngine& GetAnimEngine() const override { return AnimEngine; }
	virtual FUIAnimBaseConfig& GetAnimBaseConfig() override { return AnimBaseConfig; }
	virtual const FUIAnimBaseConfig& GetAnimBaseConfig() const override { return AnimBaseConfig; }
	virtual UObject* GetAnimOwnerObject() override { return this; }
	virtual bool IsAnimObjectValid() const override { return IsValid(this); }
	virtual void ApplyCoreAnim(float CurrentAlpha) override;
	virtual void InvalidateAnimPaint() override;
	virtual void RefreshFromTheme() override;
	virtual void CopyActiveThemeToLocal() override;
	virtual UUIAnimThemeDataAsset* GetResolvedThemeAsset() const override;
	//~ End IUIAnimPlayableInterface

	/** Smoothly opens or closes the dropdown container (ignored if empty or disabled). */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Dropdown")
	void SetOpen(bool bNewOpen, bool bInstant = false);

	/** Toggles between Open and Closed states. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Dropdown")
	void Toggle();

	/** Manually disables or enables the dropdown header with a smooth animated color transition. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Dropdown")
	void SetDropdownDisabled(bool bNewDisabled, bool bInstant = false);

	/** Updates dropdown visual/text/arrow configuration at runtime with automatic HotSwap support. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Dropdown")
	void SetDropdownConfig(const FAnimDropdownConfig& NewConfig, EUIAnimHotSwapTimePolicy HotSwapPolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime);

	/** Updates the header title text at runtime. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Dropdown")
	void SetHeaderText(const FText& NewText);

	UFUNCTION(BlueprintPure, Category = "Reactive UI|Dropdown")
	bool IsOpen() const { return bIsOpen; }

	UFUNCTION(BlueprintPure, Category = "Reactive UI|Dropdown")
	bool IsEffectivelyDisabled() const { return bManuallyDisabled || (GetContent() == nullptr); }

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Dropdown Events")
	FOnAnimDropdownStateChangedSignature OnStateChanged;

	/** Controls whether this dropdown inherits visual/font/arrow defaults from Project Default Theme, a Theme Preset, or local properties. Per-instance HeaderText and open flags are always preserved. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (ExposeOnSpawn = "true"))
	EUIAnimStyleSource StyleSource = EUIAnimStyleSource::ProjectTheme;

	/** Specific Theme DataAsset used when StyleSource == ThemePreset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (EditCondition = "StyleSource == EUIAnimStyleSource::ThemePreset", EditConditionHides, ExposeOnSpawn = "true"))
	TObjectPtr<UUIAnimThemeDataAsset> ThemePreset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FAnimDropdownConfig DropdownConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FUIAnimBaseConfig AnimBaseConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	bool bManuallyDisabled = false;

protected:
	bool ApplyThemeIfActive(bool bPreserveLiveState);
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void SyncStaticStyles();
	float MeasureExpandedHeight();
	FReply HandleHeaderClicked();

	UPROPERTY(Transient)
	FUIAnimFloat AnimatedHeight{ 0.0f, 120.0f };

	UPROPERTY(Transient)
	FUIAnimFloat AnimatedSpacing{ 0.0f, 5.0f };

	UPROPERTY(Transient)
	FUIAnimFloat ArrowRotation{ 0.0f, 180.0f };

	UPROPERTY(Transient)
	FUIAnimFloat DisabledBlend{ 0.0f, 0.0f };

	TSharedPtr<SButton> HeaderButton;
	TSharedPtr<SBorder> HeaderBorder;
	TSharedPtr<STextBlock> HeaderTextBlock;
	TSharedPtr<SBox> ArrowPivotBox;
	TSharedPtr<SImage> ArrowImage;
	TSharedPtr<SBox> HeaderBodySpacerBox;
	TSharedPtr<SBox> CollapsibleHeightBox;
	TSharedPtr<SBorder> BodyContentBorder;

	FButtonStyle TransparentButtonStyle;
	FSlateBrush HeaderBrush;
	FSlateBrush BodyBrush;

	bool bIsOpen = false;
	FUIAnimEngine AnimEngine;
};
