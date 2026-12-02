// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Curves/RichCurve.h"
#include "Slate/WidgetTransform.h"
#include "UObject/UnrealType.h"
#include "UIAnimTypes.generated.h"

class IUIAnimPlayableInterface;

/**
 * Target logical state of the procedural animation.
 * The underlying playback timer always advances forward from 0.0 to 1.0.
 */
/**
 * Controls where a Reactive UI widget inherits its visual & animation defaults from.
 */
/**
 * Distinguishes discrete Timeline-based transitions ([0..1] curve playback)
 * from Continuous Procedural Simulations (infinite DeltaTime-driven graphs, fields, and particles).
 */
UENUM(BlueprintType)
enum class EUIAnimMode : uint8
{
	/** Standard Always-Forward [0..1] timeline animation driven by FUIAnimEngine. */
	Timeline             UMETA(DisplayName = "Timeline (0..1)"),

	/** Continuous DeltaTime-driven procedural simulation driven by FUIAnimSimulationController. */
	ContinuousSimulation UMETA(DisplayName = "Continuous Simulation")
};

UENUM(BlueprintType)
enum class EUIAnimStyleSource : uint8
{
	/** Inherits from Project Settings -> Reactive UI Animation -> Default Theme (or built-in C++ defaults if unset). */
	ProjectTheme UMETA(DisplayName = "Project Default Theme"),

	/** Inherits from a specific Theme Preset DataAsset assigned on this widget (e.g., Danger / Secondary button style). */
	ThemePreset  UMETA(DisplayName = "Theme Preset Asset"),

	/** Uses this widget's own local config properties directly in the Details panel. */
	CustomLocal  UMETA(DisplayName = "Custom (Local Override)")
};

UENUM(BlueprintType)
enum class EUIAnimDirection : uint8
{
	Forward UMETA(DisplayName = "Forward (To Animated)"),
	Reverse UMETA(DisplayName = "Reverse (To Default)")
};

/**
 * Duration calculation policy when hot-swapping target parameters during active playback.
 */
UENUM(BlueprintType)
enum class EUIAnimHotSwapTimePolicy : uint8
{
	/** Preserve the remaining duration of the currently active segment. */
	KeepRemainingTime UMETA(DisplayName = "Keep Remaining Time"),

	/** Scale duration proportionally to the remaining logical timeline distance. */
	ProportionalToTimeline UMETA(DisplayName = "Proportional To Timeline"),

	/** Restart segment timer using the full base AnimDuration. */
	FullDuration UMETA(DisplayName = "Full Base Duration"),

	/** Use the caller-supplied CustomDuration value. */
	CustomDuration UMETA(DisplayName = "Custom Duration")
};

/**
 * Fixed-size curve look-up table (256 bytes, fits within L1 cache lines).
 * Provides branchless O(1) curve evaluation on worker threads without UObject pointer dereferencing.
 */
USTRUCT()
struct REACTIVEUIANIM_API FUIAnimCurveLUT
{
	GENERATED_BODY()

	static constexpr int32 NumSamples = 64;
	float Samples[NumSamples];

	FUIAnimCurveLUT()
	{
		BakeLinear();
	}

	/** Populates the table with a normalized linear ramp [0.0 .. 1.0]. */
	void BakeLinear()
	{
		constexpr float InvMax = 1.0f / static_cast<float>(NumSamples - 1);
		for (int32 i = 0; i < NumSamples; ++i)
		{
			Samples[i] = static_cast<float>(i) * InvMax;
		}
	}

	/** Samples a UCurveFloat asset once into the master table. */
	void BakeFromCurve(const UCurveFloat* CurveAsset)
	{
		if (!IsValid(CurveAsset))
		{
			BakeLinear();
			return;
		}

		const FRichCurve& RichCurve = CurveAsset->FloatCurve;
		if (RichCurve.GetNumKeys() == 0)
		{
			BakeLinear();
			return;
		}

		float MinTime = 0.0f;
		float MaxTime = 1.0f;
		RichCurve.GetTimeRange(MinTime, MaxTime);

		if (FMath::IsNearlyEqual(MinTime, MaxTime))
		{
			BakeLinear();
			return;
		}

		constexpr float InvMax = 1.0f / static_cast<float>(NumSamples - 1);
		for (int32 i = 0; i < NumSamples; ++i)
		{
			const float U = static_cast<float>(i) * InvMax;
			const float EvalTime = FMath::Lerp(MinTime, MaxTime, U);
			Samples[i] = RichCurve.Eval(EvalTime);
		}
	}

	/**
	 * Bakes a normalized forward segment [0.0 .. 1.0] from a slice [StartU -> EndU] of the master LUT.
	 * Preserves curve shape and derivative continuity during mid-flight reversals and hot-swaps.
	 */
	void BakeSegmentFromMaster(const FUIAnimCurveLUT& MasterLUT, float StartU, float EndU)
	{
		const float AlphaAtStart = MasterLUT.Sample(StartU);
		const float AlphaAtEnd = MasterLUT.Sample(EndU);
		const float AlphaSpan = AlphaAtEnd - AlphaAtStart;

		if (FMath::Abs(AlphaSpan) <= KINDA_SMALL_NUMBER)
		{
			BakeLinear();
			return;
		}

		const float InvSpan = 1.0f / AlphaSpan;
		constexpr float InvMax = 1.0f / static_cast<float>(NumSamples - 1);

		Samples[0] = 0.0f;
		for (int32 i = 1; i < NumSamples - 1; ++i)
		{
			const float LocalProgress = static_cast<float>(i) * InvMax;
			const float CurrentU = FMath::Lerp(StartU, EndU, LocalProgress);
			const float RawAlpha = MasterLUT.Sample(CurrentU);
			Samples[i] = (RawAlpha - AlphaAtStart) * InvSpan;
		}
		Samples[NumSamples - 1] = 1.0f;
	}

	/** Branchless linear interpolation between adjacent LUT samples. */
	FORCEINLINE float Sample(float NormalizedProgress) const
	{
		const float Clamped = FMath::Clamp(NormalizedProgress, 0.0f, 1.0f);
		const float ScaledIndex = Clamped * static_cast<float>(NumSamples - 1);
		const int32 Index0 = FMath::FloorToInt32(ScaledIndex);
		const int32 Index1 = FMath::Min(Index0 + 1, NumSamples - 1);
		const float Frac = ScaledIndex - static_cast<float>(Index0);

		return FMath::Lerp(Samples[Index0], Samples[Index1], Frac);
	}
};

/**
 * Shared timing, curve, and hover configuration for procedural UI animations.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FUIAnimBaseConfig
{
	GENERATED_BODY()

	/** Full transition duration in seconds between Default (0.0) and Animated (1.0) states. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Base Config", meta = (ClampMin = "0.001", UIMin = "0.01"))
	float AnimDuration = 0.25f;

	/** Optional float curve asset. Falls back to linear interpolation when null. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Base Config")
	TObjectPtr<UCurveFloat> AnimCurve = nullptr;

	/** Automatically trigger Forward animation on MouseEnter and Reverse on MouseLeave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Base Config")
	bool bIsHoverAnim = true;

	/** Loop the animation while hovered. Hidden when bIsHoverAnim is disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Base Config", meta = (EditCondition = "bIsHoverAnim", EditConditionHides))
	bool bHoverLooping = false;

	/** Ping-pong the animation while hovered. Hidden when bIsHoverAnim is disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Base Config", meta = (EditCondition = "bIsHoverAnim", EditConditionHides))
	bool bHoverPingPong = false;

	/** When enabled, hovering this widget un-hovers parent/underlying Reactive UI widgets (like a standard button). When disabled, hover passes through. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Base Config", meta = (EditCondition = "bIsHoverAnim", EditConditionHides))
	bool bBlockParentHover = true;
};

/**
 * Polymorphic base struct for all self-baking animated parameters.
 * Any UPROPERTY derived from FUIAnimParamBase is automatically discovered via reflection,
 * while regular static properties in the same config struct are ignored.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FUIAnimParamBase
{
	GENERATED_BODY()

	virtual ~FUIAnimParamBase() = default;

	/** Captures the start and target values for a new forward segment. */
	virtual void BakeForwardTransition(bool bTargetIsAnimated, bool bCaptureCurrentAsStart) {}

	/** Evaluates the current value along the active forward segment for Alpha in [0.0 .. 1.0]. */
	virtual void EvaluateForward(float BakedAlpha) {}

	/** Immediately sets the current value to either Default (false) or Animated (true). */
	virtual void SnapToState(bool bToAnimatedState) {}
};

/**
 * Animated FLinearColor parameter.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FUIAnimLinearColor : public FUIAnimParamBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Value")
	FLinearColor Default = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Value")
	FLinearColor Animated = FLinearColor::White;

	FLinearColor BakedStart = FLinearColor::White;
	FLinearColor BakedTarget = FLinearColor::White;
	FLinearColor Current = FLinearColor::White;

	FUIAnimLinearColor() = default;

	FUIAnimLinearColor(const FLinearColor& InDefault, const FLinearColor& InAnimated)
		: Default(InDefault)
		, Animated(InAnimated)
		, BakedStart(InDefault)
		, BakedTarget(InAnimated)
		, Current(InDefault)
	{
	}

	FORCEINLINE const FLinearColor& GetCurrent() const { return Current; }
	FORCEINLINE operator const FLinearColor&() const { return Current; }

	virtual void BakeForwardTransition(bool bTargetIsAnimated, bool bCaptureCurrentAsStart) override
	{
		BakedStart = bCaptureCurrentAsStart ? Current : (bTargetIsAnimated ? Default : Animated);
		BakedTarget = bTargetIsAnimated ? Animated : Default;
	}

	virtual void EvaluateForward(float BakedAlpha) override
	{
		Current = FMath::Lerp(BakedStart, BakedTarget, BakedAlpha);
	}

	virtual void SnapToState(bool bToAnimatedState) override
	{
		Current = bToAnimatedState ? Animated : Default;
		BakedStart = Current;
		BakedTarget = Current;
	}
};

/**
 * Animated scalar float parameter.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FUIAnimFloat : public FUIAnimParamBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Value")
	float Default = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Value")
	float Animated = 1.0f;

	float BakedStart = 0.0f;
	float BakedTarget = 1.0f;
	float Current = 0.0f;

	FUIAnimFloat() = default;

	FUIAnimFloat(float InDefault, float InAnimated)
		: Default(InDefault)
		, Animated(InAnimated)
		, BakedStart(InDefault)
		, BakedTarget(InAnimated)
		, Current(InDefault)
	{
	}

	FORCEINLINE float GetCurrent() const { return Current; }
	FORCEINLINE operator float() const { return Current; }

	virtual void BakeForwardTransition(bool bTargetIsAnimated, bool bCaptureCurrentAsStart) override
	{
		BakedStart = bCaptureCurrentAsStart ? Current : (bTargetIsAnimated ? Default : Animated);
		BakedTarget = bTargetIsAnimated ? Animated : Default;
	}

	virtual void EvaluateForward(float BakedAlpha) override
	{
		Current = FMath::Lerp(BakedStart, BakedTarget, BakedAlpha);
	}

	virtual void SnapToState(bool bToAnimatedState) override
	{
		Current = bToAnimatedState ? Animated : Default;
		BakedStart = Current;
		BakedTarget = Current;
	}
};

/**
 * Animated FVector2D parameter.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FUIAnimVector2D : public FUIAnimParamBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Value")
	FVector2D Default = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Value")
	FVector2D Animated = FVector2D::UnitVector;

	FVector2D BakedStart = FVector2D::ZeroVector;
	FVector2D BakedTarget = FVector2D::UnitVector;
	FVector2D Current = FVector2D::ZeroVector;

	FUIAnimVector2D() = default;

	FUIAnimVector2D(const FVector2D& InDefault, const FVector2D& InAnimated)
		: Default(InDefault)
		, Animated(InAnimated)
		, BakedStart(InDefault)
		, BakedTarget(InAnimated)
		, Current(InDefault)
	{
	}

	FORCEINLINE const FVector2D& GetCurrent() const { return Current; }
	FORCEINLINE operator const FVector2D&() const { return Current; }

	virtual void BakeForwardTransition(bool bTargetIsAnimated, bool bCaptureCurrentAsStart) override
	{
		BakedStart = bCaptureCurrentAsStart ? Current : (bTargetIsAnimated ? Default : Animated);
		BakedTarget = bTargetIsAnimated ? Animated : Default;
	}

	virtual void EvaluateForward(float BakedAlpha) override
	{
		Current = FMath::Lerp(BakedStart, BakedTarget, BakedAlpha);
	}

	virtual void SnapToState(bool bToAnimatedState) override
	{
		Current = bToAnimatedState ? Animated : Default;
		BakedStart = Current;
		BakedTarget = Current;
	}
};

/**
 * Animated FVector4 parameter.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FUIAnimVector4 : public FUIAnimParamBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Value")
	FVector4 Default = FVector4(0.f, 0.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Value")
	FVector4 Animated = FVector4(0.f, 0.f, 0.f, 0.f);

	FVector4 BakedStart = FVector4(0.f, 0.f, 0.f, 0.f);
	FVector4 BakedTarget = FVector4(0.f, 0.f, 0.f, 0.f);
	FVector4 Current = FVector4(0.f, 0.f, 0.f, 0.f);

	FUIAnimVector4() = default;

	FUIAnimVector4(const FVector4& InDefault, const FVector4& InAnimated)
		: Default(InDefault)
		, Animated(InAnimated)
		, BakedStart(InDefault)
		, BakedTarget(InAnimated)
		, Current(InDefault)
	{
	}

	FORCEINLINE const FVector4& GetCurrent() const { return Current; }
	FORCEINLINE operator const FVector4&() const { return Current; }

	virtual void BakeForwardTransition(bool bTargetIsAnimated, bool bCaptureCurrentAsStart) override
	{
		BakedStart = bCaptureCurrentAsStart ? Current : (bTargetIsAnimated ? Default : Animated);
		BakedTarget = bTargetIsAnimated ? Animated : Default;
	}

	virtual void EvaluateForward(float BakedAlpha) override
	{
		Current = FMath::Lerp(BakedStart, BakedTarget, BakedAlpha);
	}

	virtual void SnapToState(bool bToAnimatedState) override
	{
		Current = bToAnimatedState ? Animated : Default;
		BakedStart = Current;
		BakedTarget = Current;
	}
};

/**
 * Animated FWidgetTransform parameter.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FUIAnimWidgetTransform : public FUIAnimParamBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Value")
	FWidgetTransform Default;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Value")
	FWidgetTransform Animated;

	FWidgetTransform BakedStart;
	FWidgetTransform BakedTarget;
	FWidgetTransform Current;

	FORCEINLINE const FWidgetTransform& GetCurrent() const { return Current; }

	virtual void BakeForwardTransition(bool bTargetIsAnimated, bool bCaptureCurrentAsStart) override
	{
		BakedStart = bCaptureCurrentAsStart ? Current : (bTargetIsAnimated ? Default : Animated);
		BakedTarget = bTargetIsAnimated ? Animated : Default;
	}

	virtual void EvaluateForward(float BakedAlpha) override
	{
		Current.Translation = FMath::Lerp(BakedStart.Translation, BakedTarget.Translation, BakedAlpha);
		Current.Scale = FMath::Lerp(BakedStart.Scale, BakedTarget.Scale, BakedAlpha);
		Current.Shear = FMath::Lerp(BakedStart.Shear, BakedTarget.Shear, BakedAlpha);
		Current.Angle = FMath::Lerp(BakedStart.Angle, BakedTarget.Angle, BakedAlpha);
	}

	virtual void SnapToState(bool bToAnimatedState) override
	{
		Current = bToAnimatedState ? Animated : Default;
		BakedStart = Current;
		BakedTarget = Current;
	}
};

/**
 * Self-contained procedural animation playback engine.
 * Encapsulates reflection discovery, Always-Forward segment baking, HotSwap, Pause,
 * Ping-Pong/Looping state machine, and subsystem registration.
 */
struct REACTIVEUIANIM_API FUIAnimEngine
{
	TArray<FUIAnimParamBase*> DiscoveredParams;
	FUIAnimCurveLUT MasterCurveLUT;
	FUIAnimCurveLUT ActiveSegmentLUT;

	float LogicalTimelinePos = 0.0f;
	float SegmentStartLogicalPos = 0.0f;
	float SegmentEndLogicalPos = 1.0f;
	float SegmentElapsedTime = 0.0f;
	float ActiveSegmentDuration = 0.25f;
	float CurrentSegmentAlpha = 0.0f;

	EUIAnimDirection TargetDirection = EUIAnimDirection::Forward;

	uint8 bSegmentReachedEnd : 1;
	uint8 bIsAnimPlaying : 1;
	uint8 bIsAnimForced : 1;
	uint8 bIsLooping : 1;
	uint8 bIsPingPong : 1;
	uint8 bParamsDiscovered : 1;
	uint8 bIsPhysicallyHovered : 1;

	/** Number of active child/overlapping widgets currently occluding this widget's hover state. */
	int32 HoverOcclusionCount = 0;

	FUIAnimEngine()
		: bSegmentReachedEnd(false)
		, bIsAnimPlaying(false)
		, bIsAnimForced(false)
		, bIsLooping(false)
		, bIsPingPong(false)
		, bParamsDiscovered(false)
		, bIsPhysicallyHovered(false)
	{
	}

	/** Discovers animated parameters via reflection and bakes MasterCurveLUT from Owner's base config. */
	void InitializeForOwner(IUIAnimPlayableInterface& Owner);

	/** Starts or reverses playback toward RequestedDirection with explicit looping and ping-pong options. */
	void Play(IUIAnimPlayableInterface& Owner, EUIAnimDirection RequestedDirection, bool bInLooping = false, bool bInPingPong = false);

	/** Pauses playback at the exact current timeline position without snapping or resetting state. */
	void Pause(IUIAnimPlayableInterface& Owner);

	/** Reverses the current animation direction from its exact intermediate progress. */
	void Reverse(IUIAnimPlayableInterface& Owner);

	/** Recalculates and rebakes active transitions on the fly. Does nothing if not currently playing. */
	void HotSwap(IUIAnimPlayableInterface& Owner, EUIAnimHotSwapTimePolicy TimePolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime, float CustomDuration = 0.0f);

	/** Forces playback in RequestedDirection and locks out standard Play calls while bInIsForced is true. */
	void Force(IUIAnimPlayableInterface& Owner, bool bInIsForced, EUIAnimDirection RequestedDirection = EUIAnimDirection::Forward);

	/** Snaps parameters to Default (0.0) and immediately plays forward to Animated (1.0). */
	void ResetAndPlayForward(IUIAnimPlayableInterface& Owner);

	/** Immediately snaps all discovered parameters to Default or Animated and applies visuals. */
	void SnapToState(IUIAnimPlayableInterface& Owner, EUIAnimDirection StateDirection);

	/** Updates base timing/curve config and hot-swaps if currently playing. */
	void UpdateBaseConfig(IUIAnimPlayableInterface& Owner, const FUIAnimBaseConfig& NewBaseConfig, bool bHotSwapIfPlaying = true, EUIAnimHotSwapTimePolicy Policy = EUIAnimHotSwapTimePolicy::ProportionalToTimeline);

	/** Refreshes the resting visual state when idle, or triggers HotSwap if currently playing. */
	void RefreshOrHotSwap(IUIAnimPlayableInterface& Owner, EUIAnimHotSwapTimePolicy Policy = EUIAnimHotSwapTimePolicy::KeepRemainingTime);

	/** Registers or unregisters Owner in UUIAnimSubsystem (or Editor Designer preview ticker). */
	void SetActive(IUIAnimPlayableInterface& Owner, bool bNewActiveState);

	/** Bakes all discovered parameters via their polymorphic BakeForwardTransition method. */
	void BakeAllDiscoveredParams(bool bTargetIsAnimated, bool bCaptureCurrentAsStart);

	/** Phase 1: Thread-safe math evaluation executed on Worker Threads or inline on Game Thread. */
	void EvaluateMath_WorkerThread(float DeltaTime);

	/** Phase 2: Applies visuals on Game Thread and handles Ping-Pong / Looping / Completion transitions. */
	bool ApplyAndAdvanceState_GameThread(IUIAnimPlayableInterface& Owner);

	/** Evaluates all discovered parameters at an arbitrary logical position [0.0 .. 1.0] (for Designer scrubbing). */
	void ScrubToLogicalPosition(IUIAnimPlayableInterface& Owner, float InLogicalPos);

	/** Handles mouse enter with parent hover occlusion propagation (when bBlockParentHover is enabled). */
	void HandleHoverEnter(IUIAnimPlayableInterface& Owner);

	/** Handles mouse leave and restores occluded parent hover state if still physically hovered. */
	void HandleHoverLeave(IUIAnimPlayableInterface& Owner);

	/** Called by a child widget to occlude or restore this widget's hover animation. */
	void NotifyChildHoverOcclusion(IUIAnimPlayableInterface& Owner, bool bOccluded);

	/** Releases any active parent hover occlusion without triggering reverse playback (e.g. when disabled while hovered). */
	void ReleaseHoverOcclusion(IUIAnimPlayableInterface& Owner);

	/** Full teardown helper for NativeDestruct / ReleaseSlateResources / BeginDestroy (releases hover occlusion & unregisters). */
	void CleanupOnDestroy(IUIAnimPlayableInterface& Owner);

#if WITH_EDITOR
	/** Shared editor PostEditChangeProperty helper handling live HotSwap, Duration proportional scaling, and Idle scrubbing. */
	static void ApplyEditorPropertyChange(IUIAnimPlayableInterface& Instance, const FPropertyChangedEvent& PropertyChangedEvent);
#endif

	/** Scans OwnerObject and all nested user structs for properties derived from FUIAnimParamBase. */
	void DiscoverParams(UObject* OwnerObject);

private:
	void DiscoverParamsRecursive(const UStruct* StructDef, void* StructMemoryPtr);
	void SnapParamsToState(bool bToAnimatedState);
	void BakeForwardSegment(
		IUIAnimPlayableInterface& Owner,
		float StartLogicalPos,
		float EndLogicalPos,
		bool bTargetIsAnimated,
		bool bCaptureCurrentAsStart,
		float ExplicitDuration = -1.0f
	);
};

// =========================================================================================
// Continuous Procedural Simulation Controller
// =========================================================================================

/**
 * Lightweight lifecycle & timing controller for continuous procedural UI animations
 * (constellation networks, vector flow fields, background particle systems) that have no
 * finite [0..1] timeline or curve LUT, yet share the exact same multithreaded UUIAnimSubsystem.
 */
struct REACTIVEUIANIM_API FUIAnimSimulationController
{
	/** Playback speed multiplier (0.0 = frozen, 1.0 = normal, >1.0 = fast-forward). */
	float SimulationSpeed = 1.0f;

	/** Maximum delta-time step per tick to guarantee numerical physics stability during hitches. */
	float MaxSubStepDelta = 0.05f;

	/** Total elapsed scaled simulation time (in seconds). */
	float AccumulatedTime = 0.0f;

	/** Current active random seed used to initialize the simulation. */
	int32 ActiveSeed = 0;

	uint8 bIsRunning : 1;
	uint8 bIsPaused : 1;

	FUIAnimSimulationController()
		: bIsRunning(false)
		, bIsPaused(false)
	{
	}

	/** Starts ticking the simulation in UUIAnimSubsystem (or Editor Designer ticker). */
	void Start(IUIAnimPlayableInterface& Owner);

	/** Pauses simulation ticking while preserving current visual state. */
	void Pause(IUIAnimPlayableInterface& Owner);

	/** Resumes a paused simulation from its exact current state. */
	void Resume(IUIAnimPlayableInterface& Owner);

	/** Stops and unregisters the simulation from UUIAnimSubsystem. */
	void Stop(IUIAnimPlayableInterface& Owner);

	/** Safe teardown for ReleaseSlateResources / BeginDestroy / NativeDestruct. */
	void CleanupOnDestroy(IUIAnimPlayableInterface& Owner);

	/** Clamps raw DeltaTime, applies SimulationSpeed, advances AccumulatedTime, and returns scaled step. */
	float ConsumeScaledDelta(float RawDeltaTime);
};
