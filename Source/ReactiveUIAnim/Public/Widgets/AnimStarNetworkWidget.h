// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "Styling/SlateBrush.h"
#include "UIAnimSubsystem.h"
#include "AnimStarNetworkWidget.generated.h"

class SAnimStarNetwork;
class UUIAnimThemeDataAsset;

/**
 * Graph topology algorithm used to build connecting routes between star nodes.
 */
UENUM(BlueprintType)
enum class EAnimStarTopologyMode : uint8
{
	/**
	 * Connects each node to up to MaxConnectionsPerNode nearest neighbors within ConnectionRadius.
	 * Produces a rich, layered sci-fi plexus web with soft distance-based alpha fade.
	 */
	DistanceKNearest UMETA(DisplayName = "Distance K-Nearest (Plexus Web)"),

	/**
	 * Planar Gabriel Graph: connects A and B within ConnectionRadius only when no third node C
	 * lies inside the disk whose diameter is AB. Guarantees zero line crossings (hyperlane star-map style)
	 * with smooth continuous edge fade.
	 */
	GabrielPlanar    UMETA(DisplayName = "Gabriel Planar (Zero Crossings)")
};

/**
 * Boundary behavior when a node drifts toward the outer edge of the overscan simulation domain.
 */
UENUM(BlueprintType)
enum class EAnimStarBoundaryMode : uint8
{
	/** Gently curves nodes back inside the simulation bounds like sweeping air currents. */
	SoftTurn   UMETA(DisplayName = "Soft Turn (Curved Return)"),

	/** Seamlessly wraps nodes across opposite edges of the overscan domain. */
	WrapAround UMETA(DisplayName = "Wrap Around (Toroidal)")
};

/**
 * Controls how the mouse cursor ("starship") interacts with the star network.
 */
UENUM(BlueprintType)
enum class EAnimStarMouseMode : uint8
{
	/** Draws animated navigation links from the cursor to nearby stars without disturbing their motion. */
	VisualLinksOnly UMETA(DisplayName = "Visual Links Only"),

	/** Draws links and gently pushes nearby stars aside as the cursor moves through them. */
	GentleRepel     UMETA(DisplayName = "Links + Gentle Repel"),

	/** Draws links and subtly pulls nearby stars toward the cursor. */
	GentleAttract   UMETA(DisplayName = "Links + Gentle Attract"),

	/** Draws links and shifts foreground vs background depth layers for a subtle 2.5D parallax effect. */
	DepthParallax   UMETA(DisplayName = "Links + 2.5D Depth Parallax")
};

/**
 * Full configuration for UAnimStarNetworkWidget (continuous procedural constellation / star-map background).
 * Every physical, topological, and visual constant is exposed for live tweaking and Theme DataAsset presets.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FAnimStarNetworkConfig
{
	GENERATED_BODY()

	// =========================================================================================
	// Grid & Spawn
	// =========================================================================================

	/** Number of visible horizontal grid cells used for stratified spawning & occupancy steering. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Grid & Spawn", meta = (ClampMin = "2", ClampMax = "32", UIMin = "3", UIMax = "20"))
	int32 GridColumns = 8;

	/** Number of visible vertical grid cells used for stratified spawning & occupancy steering. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Grid & Spawn", meta = (ClampMin = "2", ClampMax = "24", UIMin = "3", UIMax = "14"))
	int32 GridRows = 5;

	/** Fraction of total cells populated with star nodes (0.70-0.85 leaves free neighbor cells for organic flow). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Grid & Spawn", meta = (ClampMin = "0.15", ClampMax = "0.95", UIMin = "0.3", UIMax = "0.9"))
	float CellFillRatio = 0.78f;

	/** Random spawn offset inside each cell (0 = exact cell center, 1 = anywhere inside cell). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Grid & Spawn", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CellJitter = 0.75f;

	/** Extra ring of offscreen cells beyond all 4 viewport edges so routes extend naturally off-screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Grid & Spawn", meta = (ClampMin = "0", ClampMax = "3"))
	int32 OverscanCells = 1;

	/** Fixed seed for reproducible layouts (0 = generate a fresh random seed on each start/reseed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Grid & Spawn", meta = (ClampMin = "0"))
	int32 RandomSeed = 0;

	/** Run live simulation preview directly inside the UMG Designer viewport. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Grid & Spawn")
	bool bAnimateInDesigner = true;

	// =========================================================================================
	// Motion & Directional Cell Steering
	// =========================================================================================

	/** Global simulation speed multiplier (0 = frozen, 1 = normal, >1 = faster). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Motion", meta = (ClampMin = "0.0", UIMax = "3.0"))
	float SimulationSpeed = 1.0f;

	/** Minimum drift speed in Slate pixels per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Motion", meta = (ClampMin = "1.0", UIMax = "200.0"))
	float MinSpeed = 16.0f;

	/** Maximum drift speed in Slate pixels per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Motion", meta = (ClampMin = "1.0", UIMax = "300.0"))
	float MaxSpeed = 38.0f;

	/** Maximum angular turn rate in degrees per second (lower = wider, smoother arcs with zero twitching). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Motion", meta = (ClampMin = "5.0", ClampMax = "360.0", UIMin = "15.0", UIMax = "180.0"))
	float MaxTurnRateDegPerSec = 55.0f;

	/** Steering weight pulling each node smoothly toward its claimed neighbor cell target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Motion", meta = (ClampMin = "0.0", UIMax = "5.0"))
	float CellSeekWeight = 1.0f;

	/** Fraction of cell size at which a node claims its next neighbor cell (fly-by waypoint without stopping). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Motion", meta = (ClampMin = "0.1", ClampMax = "0.9"))
	float ArrivalRadiusFraction = 0.4f;

	/** Momentum exponent favoring cells aligned with current heading (higher = straighter sweeping trajectories). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Motion", meta = (ClampMin = "0.0", ClampMax = "8.0", UIMin = "0.5", UIMax = "6.0"))
	float ForwardBiasExponent = 3.0f;

	/** Minimal weight for choosing the exact opposite cell (prevents abrupt 180-degree reversals unless boxed in). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Motion", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float BacktrackWeight = 0.02f;

	/** How nodes behave when reaching the outer edge of the overscan domain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Motion")
	EAnimStarBoundaryMode BoundaryMode = EAnimStarBoundaryMode::SoftTurn;

	/** Strength of inward curved steering when BoundaryMode == SoftTurn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Motion", meta = (ClampMin = "0.1", UIMax = "8.0", EditCondition = "BoundaryMode == EAnimStarBoundaryMode::SoftTurn", EditConditionHides))
	float BoundaryTurnStrength = 2.5f;

	// =========================================================================================
	// Vector Flow Field (2D Curl Noise — "Air Currents")
	// =========================================================================================

	/** Strength of the divergence-free 2D Curl Noise vector field curving trajectories organically. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Flow Field", meta = (ClampMin = "0.0", UIMax = "4.0"))
	float FlowStrength = 0.7f;

	/** Spatial frequency of the flow field (smaller = larger sweeping currents across the screen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Flow Field", meta = (ClampMin = "0.0002", ClampMax = "0.02", UIMin = "0.0005", UIMax = "0.008"))
	float FlowNoiseScale = 0.0022f;

	/** How fast the flow field evolves over time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Flow Field", meta = (ClampMin = "0.0", UIMax = "1.0"))
	float FlowTimeSpeed = 0.07f;

	// =========================================================================================
	// Inter-Node Gravity / Soft Repulsion & Swirl
	// =========================================================================================

	/** Distance (in pixels) within which neighboring star systems repel each other to avoid collisions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Repulsion", meta = (ClampMin = "0.0", UIMax = "300.0"))
	float RepulsionRadius = 75.0f;

	/** Strength of quadratic soft repulsion preventing star nodes from colliding or overlapping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Repulsion", meta = (ClampMin = "0.0", UIMax = "10.0"))
	float RepulsionStrength = 2.4f;

	/** Subtle tangential deflection when two systems pass close by (creates graceful slingshot/orbital curves). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Repulsion", meta = (ClampMin = "0.0", UIMax = "3.0"))
	float OrbitalSwirlStrength = 0.45f;

	// =========================================================================================
	// Connections & Graph Topology
	// =========================================================================================

	/** Algorithm used to connect star nodes into a route network. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Connections")
	EAnimStarTopologyMode TopologyMode = EAnimStarTopologyMode::DistanceKNearest;

	/** Maximum connection distance between two star systems in pixels. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Connections", meta = (ClampMin = "20.0", UIMax = "600.0"))
	float ConnectionRadius = 215.0f;

	/** Maximum number of outgoing/shared links per node (keeps web readable and clean). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Connections", meta = (ClampMin = "1", ClampMax = "12"))
	int32 MaxConnectionsPerNode = 4;

	/** Base color of star-to-star route lines. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Connections")
	FLinearColor EdgeColor = FLinearColor(0.75f, 0.85f, 1.0f, 1.0f);

	/** Line thickness in Slate pixels. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Connections", meta = (ClampMin = "0.4", ClampMax = "6.0"))
	float EdgeThickness = 1.15f;

	/** Maximum opacity of a star-to-star route line when nodes are close. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Connections", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float EdgeMaxAlpha = 0.42f;

	// =========================================================================================
	// Node Visuals & 2.5D Depth
	// =========================================================================================

	/** Optional custom texture/material brush for star nodes (leave ResourceObject empty for crisp default squares). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Nodes")
	FSlateBrush NodeBrush;

	/** Base tint of star system nodes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Nodes")
	FLinearColor NodeColor = FLinearColor(0.92f, 0.96f, 1.0f, 1.0f);

	/** Minimum node core size in pixels (used for distant background nodes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Nodes", meta = (ClampMin = "1.0", UIMax = "24.0"))
	float NodeMinSize = 3.2f;

	/** Maximum node core size in pixels (used for foreground nodes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Nodes", meta = (ClampMin = "1.0", UIMax = "32.0"))
	float NodeMaxSize = 6.8f;

	/** Soft outer halo scale multiplier around each star node (set NodeGlowAlpha to 0 to disable). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Nodes", meta = (ClampMin = "1.0", ClampMax = "5.0"))
	float NodeGlowScale = 2.2f;

	/** Opacity of the subtle outer glow behind each star node. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Nodes", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NodeGlowAlpha = 0.16f;

	/** Enables 2.5D depth variation (modulates node size, brightness, speed, and parallax). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Nodes")
	bool bEnableDepthLayers = true;

	/** Minimum depth brightness/speed multiplier for farthest background stars. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Nodes", meta = (ClampMin = "0.15", ClampMax = "1.0", EditCondition = "bEnableDepthLayers", EditConditionHides))
	float MinDepthFactor = 0.38f;

	// =========================================================================================
	// Mouse Cursor ("Starship")
	// =========================================================================================

	/** Enables live mouse cursor ("starship") links and optional field/parallax interaction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Mouse Starship")
	bool bEnableMouseInteraction = true;

	/** How the mouse starship interacts with nearby star systems. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Mouse Starship", meta = (EditCondition = "bEnableMouseInteraction", EditConditionHides))
	EAnimStarMouseMode MouseFieldMode = EAnimStarMouseMode::DepthParallax;

	/** Maximum distance (in pixels) at which the mouse starship connects to nearby star systems. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Mouse Starship", meta = (ClampMin = "20.0", UIMax = "600.0", EditCondition = "bEnableMouseInteraction", EditConditionHides))
	float MouseConnectionRadius = 240.0f;

	/** Maximum simultaneous routes linking the mouse starship to nearby stars. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Mouse Starship", meta = (ClampMin = "0", ClampMax = "16", EditCondition = "bEnableMouseInteraction", EditConditionHides))
	int32 MouseMaxConnections = 5;

	/** Color of navigation lines radiating from the mouse starship. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Mouse Starship", meta = (EditCondition = "bEnableMouseInteraction", EditConditionHides))
	FLinearColor MouseEdgeColor = FLinearColor(0.45f, 0.80f, 1.0f, 0.72f);

	/** Thickness of mouse starship connection lines in Slate pixels. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Mouse Starship", meta = (ClampMin = "0.4", ClampMax = "6.0", EditCondition = "bEnableMouseInteraction", EditConditionHides))
	float MouseEdgeThickness = 1.35f;

	/** Smoothing speed of the virtual starship cursor trailing the OS mouse (higher = snappier). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Mouse Starship", meta = (ClampMin = "1.0", ClampMax = "60.0", EditCondition = "bEnableMouseInteraction", EditConditionHides))
	float MouseSmoothingSpeed = 12.0f;

	/** Influence radius for GentleRepel / GentleAttract mouse modes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Mouse Starship", meta = (ClampMin = "20.0", UIMax = "500.0", EditCondition = "bEnableMouseInteraction && (MouseFieldMode == EAnimStarMouseMode::GentleRepel || MouseFieldMode == EAnimStarMouseMode::GentleAttract)", EditConditionHides))
	float MouseForceRadius = 180.0f;

	/** Force strength for GentleRepel / GentleAttract mouse modes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Mouse Starship", meta = (ClampMin = "0.0", UIMax = "10.0", EditCondition = "bEnableMouseInteraction && (MouseFieldMode == EAnimStarMouseMode::GentleRepel || MouseFieldMode == EAnimStarMouseMode::GentleAttract)", EditConditionHides))
	float MouseForceStrength = 2.0f;

	/** Maximum pixel shift for foreground stars in DepthParallax mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Star Network|Mouse Starship", meta = (ClampMin = "0.0", UIMax = "80.0", EditCondition = "bEnableMouseInteraction && MouseFieldMode == EAnimStarMouseMode::DepthParallax", EditConditionHides))
	float MouseParallaxStrength = 20.0f;
};

/**
 * Render-ready immutable snapshot structs swapped cleanly between Worker Thread and Game Thread.
 */
struct FStarNodeRenderItem
{
	FVector2f Position;
	float HalfSize = 2.5f;
	float GlowHalfSize = 5.5f;
	FColor CoreColor = FColor::White;
	FColor GlowColor = FColor::Transparent;
};

struct FStarEdgeRenderItem
{
	FVector2f Start;
	FVector2f End;
	float HalfThickness = 0.6f;
	FColor StartColor = FColor::White;
	FColor EndColor = FColor::White;
};

struct FStarNetworkRenderSnapshot
{
	TArray<FStarNodeRenderItem> Nodes;
	TArray<FStarEdgeRenderItem> Edges;
};

/**
 * Continuous procedural star-map / constellation background animation widget.
 *
 * Architecture highlights:
 * - Runs all physics (Stratified Grid + Momentum-Weighted Cell Steering + 2D Curl Noise Flow Field +
 *   Soft Repulsion & Orbital Swirl) and Graph Topology (DistanceKNearest / GabrielPlanar) on Worker Threads
 *   via UUIAnimSubsystem::ParallelFor into a double-buffered snapshot.
 * - Renders the entire network (hundreds of gradient-faded routes + depth-layered star nodes) in
 *   2 batched Slate MakeCustomVerts draw calls with zero child UWidget allocations.
 * - Tracks the mouse cursor ("starship") even underneath opaque Pause Menu buttons and panels.
 */
UCLASS(Blueprintable, BlueprintType, meta = (DisplayName = "Anim Star Network"))
class REACTIVEUIANIM_API UAnimStarNetworkWidget : public UWidget, public IUIAnimPlayableInterface
{
	GENERATED_BODY()

public:
	UAnimStarNetworkWidget(const FObjectInitializer& ObjectInitializer);

	//~ Begin UWidget / UObject Interface
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void BeginDestroy() override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	//~ End UWidget / UObject Interface

	//~ Begin IUIAnimPlayableInterface
	virtual EUIAnimMode GetAnimMode() const override { return EUIAnimMode::ContinuousSimulation; }
	virtual FUIAnimSimulationController* GetSimulationController() override { return &SimController; }
	virtual const FUIAnimSimulationController* GetSimulationController() const override { return &SimController; }
	virtual void ResetSimulation(int32 NewSeed = 0) override;

	virtual FUIAnimEngine& GetAnimEngine() override { return DummyTimelineEngine; }
	virtual const FUIAnimEngine& GetAnimEngine() const override { return DummyTimelineEngine; }
	virtual FUIAnimBaseConfig& GetAnimBaseConfig() override { return DummyBaseConfig; }
	virtual const FUIAnimBaseConfig& GetAnimBaseConfig() const override { return DummyBaseConfig; }
	virtual UObject* GetAnimOwnerObject() override { return this; }
	virtual bool IsAnimObjectValid() const override { return IsValid(this); }
	virtual void ApplyCoreAnim(float CurrentAlpha) override {}
	virtual void InvalidateAnimPaint() override;
	virtual void EvaluateAnimMath_WorkerThread(float DeltaTime) override;
	virtual bool ApplyAnimVisuals_GameThread() override;
	virtual void RefreshFromTheme() override;
	virtual void CopyActiveThemeToLocal() override;
	virtual UUIAnimThemeDataAsset* GetResolvedThemeAsset() const override;
	//~ End IUIAnimPlayableInterface

	/** Starts or resumes the continuous star-network simulation. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Star Network")
	void PlaySimulation();

	/** Pauses the simulation in place without resetting node positions. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Star Network")
	void PauseSimulation();

	/** Updates simulation playback speed smoothly at runtime (0 = frozen, 1 = normal). */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Star Network")
	void SetSimulationSpeed(float NewSpeed);

	/** Respawns the star network with a new seed (0 = random). */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Star Network")
	void ReseedNetwork(int32 NewSeed = 0);

	/** Live-updates StarNetworkConfig at runtime without resetting node positions (unless grid dimensions changed). */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Star Network")
	void SetStarNetworkConfig(const FAnimStarNetworkConfig& NewConfig);

	/** Controls whether this widget inherits defaults from Project Default Theme, a Theme Preset, or local properties. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme")
	EUIAnimStyleSource StyleSource = EUIAnimStyleSource::ProjectTheme;

	/** Specific Theme DataAsset used when StyleSource == ThemePreset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (EditCondition = "StyleSource == EUIAnimStyleSource::ThemePreset", EditConditionHides))
	TObjectPtr<UUIAnimThemeDataAsset> ThemePreset = nullptr;

	/** All tunable physics, grid, topology, visual, and mouse starship parameters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config")
	FAnimStarNetworkConfig NetworkConfig;

	/** Read-only access to the active FrontBuffer snapshot for SAnimStarNetwork::OnPaint on Game Thread. */
	const FStarNetworkRenderSnapshot& GetFrontRenderSnapshot() const { return RenderBuffers[FrontBufferIndex]; }
	const FSlateBrush& GetNodeBrush() const { return NetworkConfig.NodeBrush; }
	const FSlateBrush& GetDefaultWhiteBrush() const { return DefaultWhiteBrush; }
	bool ShouldKeepDesignerActiveTimer() const { return SimController.bIsRunning && !SimController.bIsPaused && (!IsDesignTime() || NetworkConfig.bAnimateInDesigner); }

protected:
	struct FStarNodeState
	{
		FVector2f Position = FVector2f::ZeroVector;
		FVector2f Velocity = FVector2f::ZeroVector;
		FVector2f TargetPos = FVector2f::ZeroVector;
		float DesiredSpeed = 24.0f;
		float Depth = 1.0f;
		int32 CurrentCellX = 0;
		int32 CurrentCellY = 0;
		int32 TargetCellX = -1;
		int32 TargetCellY = -1;
		int32 ConnectionCount = 0;
	};

	virtual TSharedRef<SWidget> RebuildWidget() override;
	bool ApplyThemeIfActive(bool bPreserveLiveState);
	void SyncConfigToWorker(bool bForceRespawn);
	void RespawnNodes_Worker(const FAnimStarNetworkConfig& Cfg, FVector2f ViewSize);
	void PickNextTargetCell_Worker(int32 NodeIdx, const FAnimStarNetworkConfig& Cfg);
	void BuildTopologyEdges_Worker(const FAnimStarNetworkConfig& Cfg, FStarNetworkRenderSnapshot& OutSnapshot, FVector2f ParallaxOffset);

	TSharedPtr<SAnimStarNetwork> SlateStarWidget;

	UPROPERTY(Transient)
	FSlateBrush DefaultWhiteBrush;

	FUIAnimSimulationController SimController;
	FUIAnimEngine DummyTimelineEngine;
	FUIAnimBaseConfig DummyBaseConfig;

	// Double-buffered render snapshots (Worker writes BackBufferIndex, Game Thread reads FrontBufferIndex)
	FStarNetworkRenderSnapshot RenderBuffers[2];
	int32 FrontBufferIndex = 0;
	int32 BackBufferIndex = 1;

	// Worker-thread simulation state (flat, cache-friendly, zero per-frame heap allocs)
	FAnimStarNetworkConfig WorkerConfig;
	TArray<FStarNodeState> Nodes;
	TArray<int32> CellReservations;
	TArray<int32> SpatialHead;
	TArray<int32> SpatialNext;

	// Reusable scratch buffers for neighbor sorting
	struct FNeighborCandidate
	{
		int32 OtherIndex = -1;
		float DistSq = 0.0f;
	};
	TArray<FNeighborCandidate> NeighborScratch;

	int32 TotalGridCols = 0;
	int32 TotalGridRows = 0;
	float CellWidth = 100.0f;
	float CellHeight = 100.0f;
	FVector2f SimOrigin = FVector2f::ZeroVector;
	FVector2f SimExtent = FVector2f(800.0f, 450.0f);

	// Game-Thread -> Worker-Thread inputs refreshed each frame
	FVector2f CachedViewportSize = FVector2f(1280.0f, 720.0f);
	FVector2f CachedRawMousePos = FVector2f::ZeroVector;
	FVector2f SmoothedMousePos = FVector2f::ZeroVector;
	FVector2f CachedParallaxNorm = FVector2f::ZeroVector;
	FVector2f SmoothedParallaxOffset = FVector2f::ZeroVector;
	bool bHasMouseInViewport = false;
	bool bMouseInitialized = false;
	bool bNeedsRespawn = true;

	FRandomStream RandStream;
};
