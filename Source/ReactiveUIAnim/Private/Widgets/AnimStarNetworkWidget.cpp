// Copyright Epic Games, Inc. All Rights Reserved.

#include "Widgets/AnimStarNetworkWidget.h"
#include "UIAnimThemeDataAsset.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SLeafWidget.h"

#define LOCTEXT_NAMESPACE "UMG"

// =========================================================================================
// Fast Thread-Safe 2D Value/Gradient Noise & Divergence-Free Curl Noise (Zero UObject Calls)
// =========================================================================================

namespace StarNetworkMath
{
	static FORCEINLINE float Hash2D(int32 X, int32 Y, uint32 Seed)
	{
		uint32 H = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u + Seed * 1442695041u;
		H = (H ^ (H >> 13)) * 1274126177u;
		H ^= (H >> 16);
		return static_cast<float>(H & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
	}

	static FORCEINLINE float Fade(float T)
	{
		return T * T * T * (T * (T * 6.0f - 15.0f) + 10.0f);
	}

	static float SmoothNoise2D(float X, float Y, uint32 Seed)
	{
		const int32 Xi = FMath::FloorToInt(X);
		const int32 Yi = FMath::FloorToInt(Y);
		const float Xf = X - static_cast<float>(Xi);
		const float Yf = Y - static_cast<float>(Yi);

		const float U = Fade(Xf);
		const float V = Fade(Yf);

		const float N00 = Hash2D(Xi, Yi, Seed);
		const float N10 = Hash2D(Xi + 1, Yi, Seed);
		const float N01 = Hash2D(Xi, Yi + 1, Seed);
		const float N11 = Hash2D(Xi + 1, Yi + 1, Seed);

		const float Nx0 = FMath::Lerp(N00, N10, U);
		const float Nx1 = FMath::Lerp(N01, N11, U);
		return FMath::Lerp(Nx0, Nx1, V);
	}

	/**
	 * Computes a smooth, divergence-free 2D Curl vector from a scalar noise potential.
	 * Produces organic sweeping air-current trajectories without artificial clumping/sinks.
	 */
	static FVector2f SampleCurlFlow2D(float X, float Y, float Time, uint32 Seed)
	{
		constexpr float Eps = 0.05f;
		const float Px = X + Time * 0.37f;
		const float Py = Y + Time * 0.61f;

		const float NRight = SmoothNoise2D(Px + Eps, Py, Seed);
		const float NLeft  = SmoothNoise2D(Px - Eps, Py, Seed);
		const float NUp    = SmoothNoise2D(Px, Py + Eps, Seed);
		const float NDown  = SmoothNoise2D(Px, Py - Eps, Seed);

		const float dNdX = (NRight - NLeft) / (2.0f * Eps);
		const float dNdY = (NUp - NDown) / (2.0f * Eps);

		// 2D curl of scalar potential: (dN/dy, -dN/dx)
		FVector2f Curl(dNdY, -dNdX);
		const float LenSq = Curl.SizeSquared();
		if (LenSq > 1e-6f)
		{
			Curl *= FMath::InvSqrt(LenSq);
		}
		return Curl;
	}

	static FORCEINLINE float SmoothStep01(float X)
	{
		const float T = FMath::Clamp(X, 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}
}

// =========================================================================================
// Batched Slate Leaf Renderer (2 MakeCustomVerts Draw Calls for Entire Network)
// =========================================================================================

class SAnimStarNetwork : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SAnimStarNetwork)
		: _OwnerWidget(nullptr)
	{}
		SLATE_ARGUMENT(TWeakObjectPtr<UAnimStarNetworkWidget>, OwnerWidget)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		OwnerWidget = InArgs._OwnerWidget;
		EnsureActiveTimerRegistered();
	}

	void EnsureActiveTimerRegistered()
	{
		if (!ActiveTimerHandle.IsValid())
		{
			ActiveTimerHandle = RegisterActiveTimer(
				0.0f,
				FWidgetActiveTimerDelegate::CreateSP(this, &SAnimStarNetwork::HandleActiveTimer)
			);
		}
	}

	EActiveTimerReturnType HandleActiveTimer(double InCurrentTime, float InDeltaTime)
	{
		const UAnimStarNetworkWidget* Owner = OwnerWidget.Get();
		if (IsValid(Owner) && Owner->ShouldKeepDesignerActiveTimer())
		{
			return EActiveTimerReturnType::Continue;
		}
		ActiveTimerHandle.Reset();
		return EActiveTimerReturnType::Stop;
	}

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		return FVector2D(640.0, 360.0);
	}

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override
	{
		const UAnimStarNetworkWidget* Owner = OwnerWidget.Get();
		if (!IsValid(Owner) || !FSlateApplication::IsInitialized())
		{
			return LayerId;
		}

		const FStarNetworkRenderSnapshot& Snapshot = Owner->GetFrontRenderSnapshot();
		const FSlateRenderTransform& RenderTransform = AllottedGeometry.GetAccumulatedRenderTransform();
		const float WidgetOpacity = InWidgetStyle.GetColorAndOpacityTint().A;
		if (WidgetOpacity <= KINDA_SMALL_NUMBER)
		{
			return LayerId;
		}

		const FSlateBrush& EngineWhiteBrush = Owner->GetDefaultWhiteBrush();
		const FSlateBrush* FallbackBoxBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
		const FSlateBrush* WhiteBrush = (EngineWhiteBrush.GetResourceObject() != nullptr) ? &EngineWhiteBrush : FallbackBoxBrush;
		if (!WhiteBrush)
		{
			return LayerId;
		}

		FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer();
		if (!Renderer)
		{
			return LayerId;
		}

		// --- Pass 1: Batched Gradient Edges (1 Draw Call) ---
		if (Snapshot.Edges.Num() > 0)
		{
			const FSlateResourceHandle EdgeResource = Renderer->GetResourceHandle(*WhiteBrush);
			if (EdgeResource.IsValid())
			{
				TArray<FSlateVertex> EdgeVerts;
				TArray<SlateIndex> EdgeIndices;
				EdgeVerts.Reserve(Snapshot.Edges.Num() * 4);
				EdgeIndices.Reserve(Snapshot.Edges.Num() * 6);

				for (const FStarEdgeRenderItem& Edge : Snapshot.Edges)
				{
					const FVector2f Delta = Edge.End - Edge.Start;
					const float LenSq = Delta.SizeSquared();
					if (LenSq < 0.25f)
					{
						continue;
					}

					const float InvLen = FMath::InvSqrt(LenSq);
					const FVector2f Perp(-Delta.Y * InvLen * Edge.HalfThickness, Delta.X * InvLen * Edge.HalfThickness);

					FColor C0 = Edge.StartColor;
					FColor C1 = Edge.EndColor;
					C0.A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(static_cast<float>(C0.A) * WidgetOpacity), 0, 255));
					C1.A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(static_cast<float>(C1.A) * WidgetOpacity), 0, 255));

					const SlateIndex BaseIdx = static_cast<SlateIndex>(EdgeVerts.Num());
					EdgeVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RenderTransform, Edge.Start - Perp, FVector2f(0.0f, 0.0f), C0));
					EdgeVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RenderTransform, Edge.Start + Perp, FVector2f(0.0f, 1.0f), C0));
					EdgeVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RenderTransform, Edge.End + Perp,   FVector2f(1.0f, 1.0f), C1));
					EdgeVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RenderTransform, Edge.End - Perp,   FVector2f(1.0f, 0.0f), C1));

					EdgeIndices.Add(BaseIdx + 0);
					EdgeIndices.Add(BaseIdx + 1);
					EdgeIndices.Add(BaseIdx + 2);
					EdgeIndices.Add(BaseIdx + 0);
					EdgeIndices.Add(BaseIdx + 2);
					EdgeIndices.Add(BaseIdx + 3);
				}

				if (EdgeIndices.Num() > 0)
				{
					FSlateDrawElement::MakeCustomVerts(
						OutDrawElements,
						LayerId,
						EdgeResource,
						EdgeVerts,
						EdgeIndices,
						nullptr,
						0,
						0
					);
				}
			}
			else
			{
				// Fallback to MakeLines if no texture resource handle is available
				for (const FStarEdgeRenderItem& Edge : Snapshot.Edges)
				{
					FLinearColor LineCol = FLinearColor::FromSRGBColor(Edge.StartColor);
					LineCol.A *= WidgetOpacity;
					TArray<FVector2D> LinePts{ FVector2D(Edge.Start), FVector2D(Edge.End) };
					FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), LinePts, ESlateDrawEffect::None, LineCol, true, Edge.HalfThickness * 2.0f);
				}
			}
		}

		// --- Pass 2: Batched Star Nodes & Soft Glows (1 Draw Call) ---
		if (Snapshot.Nodes.Num() > 0)
		{
			const FSlateBrush& CustomNodeBrush = Owner->GetNodeBrush();
			const FSlateBrush* ActiveNodeBrush = (CustomNodeBrush.GetResourceObject() != nullptr) ? &CustomNodeBrush : WhiteBrush;
			const FSlateResourceHandle NodeResource = Renderer->GetResourceHandle(*ActiveNodeBrush);

			if (NodeResource.IsValid())
			{
				TArray<FSlateVertex> NodeVerts;
				TArray<SlateIndex> NodeIndices;
				NodeVerts.Reserve(Snapshot.Nodes.Num() * 8);
				NodeIndices.Reserve(Snapshot.Nodes.Num() * 12);

				auto EmitQuad = [&](const FVector2f& Center, float HalfSz, FColor Col)
				{
					Col.A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(static_cast<float>(Col.A) * WidgetOpacity), 0, 255));
					if (Col.A == 0 || HalfSz <= 0.1f)
					{
						return;
					}
					const SlateIndex Base = static_cast<SlateIndex>(NodeVerts.Num());
					NodeVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RenderTransform, Center + FVector2f(-HalfSz, -HalfSz), FVector2f(0.0f, 0.0f), Col));
					NodeVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RenderTransform, Center + FVector2f( HalfSz, -HalfSz), FVector2f(1.0f, 0.0f), Col));
					NodeVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RenderTransform, Center + FVector2f( HalfSz,  HalfSz), FVector2f(1.0f, 1.0f), Col));
					NodeVerts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RenderTransform, Center + FVector2f(-HalfSz,  HalfSz), FVector2f(0.0f, 1.0f), Col));

					NodeIndices.Add(Base + 0);
					NodeIndices.Add(Base + 1);
					NodeIndices.Add(Base + 2);
					NodeIndices.Add(Base + 0);
					NodeIndices.Add(Base + 2);
					NodeIndices.Add(Base + 3);
				};

				for (const FStarNodeRenderItem& Node : Snapshot.Nodes)
				{
					if (Node.GlowColor.A > 0)
					{
						EmitQuad(Node.Position, Node.GlowHalfSize, Node.GlowColor);
					}
					EmitQuad(Node.Position, Node.HalfSize, Node.CoreColor);
				}

				if (NodeIndices.Num() > 0)
				{
					FSlateDrawElement::MakeCustomVerts(
						OutDrawElements,
						LayerId + 1,
						NodeResource,
						NodeVerts,
						NodeIndices,
						nullptr,
						0,
						0
					);
				}
			}
			else if (FallbackBoxBrush)
			{
				for (const FStarNodeRenderItem& Node : Snapshot.Nodes)
				{
					FLinearColor CoreCol = FLinearColor::FromSRGBColor(Node.CoreColor);
					CoreCol.A *= WidgetOpacity;
					const FVector2f Sz(Node.HalfSize * 2.0f, Node.HalfSize * 2.0f);
					const FVector2f TopLeft = Node.Position - FVector2f(Node.HalfSize, Node.HalfSize);
					FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(Sz, FSlateLayoutTransform(TopLeft)), FallbackBoxBrush, ESlateDrawEffect::None, CoreCol);
				}
			}
		}

		return LayerId + 2;
	}

private:
	TWeakObjectPtr<UAnimStarNetworkWidget> OwnerWidget;
	TWeakPtr<FActiveTimerHandle> ActiveTimerHandle;
};

// =========================================================================================
// UAnimStarNetworkWidget Implementation
// =========================================================================================

UAnimStarNetworkWidget::UAnimStarNetworkWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetClipping(EWidgetClipping::ClipToBounds);

	DefaultWhiteBrush.DrawAs = ESlateBrushDrawType::Image;
	DefaultWhiteBrush.ImageSize = FVector2D(16.0, 16.0);
	DefaultWhiteBrush.TintColor = FSlateColor(FLinearColor::White);
	static ConstructorHelpers::FObjectFinderOptional<UTexture2D> WhiteTexFinder(TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
	if (WhiteTexFinder.Succeeded())
	{
		DefaultWhiteBrush.SetResourceObject(WhiteTexFinder.Get());
	}

	NetworkConfig.NodeBrush.DrawAs = ESlateBrushDrawType::Image;
	NetworkConfig.NodeBrush.ImageSize = FVector2D(8.0, 8.0);
}

TSharedRef<SWidget> UAnimStarNetworkWidget::RebuildWidget()
{
	SlateStarWidget = SNew(SAnimStarNetwork)
		.OwnerWidget(this);

	return SlateStarWidget.ToSharedRef();
}

void UAnimStarNetworkWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	ApplyThemeIfActive(false);

	const bool bGridChanged =
		WorkerConfig.GridColumns != NetworkConfig.GridColumns ||
		WorkerConfig.GridRows != NetworkConfig.GridRows ||
		!FMath::IsNearlyEqual(WorkerConfig.CellFillRatio, NetworkConfig.CellFillRatio, 0.001f) ||
		WorkerConfig.OverscanCells != NetworkConfig.OverscanCells ||
		WorkerConfig.RandomSeed != NetworkConfig.RandomSeed;

	SyncConfigToWorker(bGridChanged || Nodes.IsEmpty());

	const bool bShouldRun = IsDesignTime() ? NetworkConfig.bAnimateInDesigner : true;
	if (bShouldRun)
	{
		// Produce an immediate frame so Designer & first runtime frame are never blank
		if (bNeedsRespawn)
		{
			EvaluateAnimMath_WorkerThread(0.016f);
			Swap(FrontBufferIndex, BackBufferIndex);
			InvalidateAnimPaint();
		}
		SimController.Start(*this);
		if (SlateStarWidget.IsValid()) { SlateStarWidget->EnsureActiveTimerRegistered(); }
	}
	else
	{
		SimController.Pause(*this);
		if (bNeedsRespawn)
		{
			EvaluateAnimMath_WorkerThread(0.016f);
			Swap(FrontBufferIndex, BackBufferIndex);
			InvalidateAnimPaint();
		}
	}
}

void UAnimStarNetworkWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	SimController.CleanupOnDestroy(*this);
	SlateStarWidget.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UAnimStarNetworkWidget::BeginDestroy()
{
	SimController.CleanupOnDestroy(*this);
	Super::BeginDestroy();
}

void UAnimStarNetworkWidget::SyncConfigToWorker(bool bForceRespawn)
{
	WorkerConfig = NetworkConfig;
	SimController.SimulationSpeed = FMath::Max(0.0f, NetworkConfig.SimulationSpeed);
	if (bForceRespawn)
	{
		bNeedsRespawn = true;
	}
}

void UAnimStarNetworkWidget::PlaySimulation()
{
	SimController.Start(*this);
	if (SlateStarWidget.IsValid()) { SlateStarWidget->EnsureActiveTimerRegistered(); }
}

void UAnimStarNetworkWidget::PauseSimulation()
{
	SimController.Pause(*this);
}

void UAnimStarNetworkWidget::SetSimulationSpeed(float NewSpeed)
{
	NetworkConfig.SimulationSpeed = FMath::Max(0.0f, NewSpeed);
	WorkerConfig.SimulationSpeed = NetworkConfig.SimulationSpeed;
	SimController.SimulationSpeed = NetworkConfig.SimulationSpeed;
}

void UAnimStarNetworkWidget::ReseedNetwork(int32 NewSeed)
{
	ResetSimulation(NewSeed);
}

void UAnimStarNetworkWidget::ResetSimulation(int32 NewSeed)
{
	if (NewSeed > 0)
	{
		NetworkConfig.RandomSeed = NewSeed;
	}
	SimController.ActiveSeed = (NewSeed > 0) ? NewSeed : (NetworkConfig.RandomSeed > 0 ? NetworkConfig.RandomSeed : FMath::Rand());
	SyncConfigToWorker(true);

	// Immediately step one frame so the new layout is visible even if paused
	EvaluateAnimMath_WorkerThread(0.016f);
	Swap(FrontBufferIndex, BackBufferIndex);
	InvalidateAnimPaint();
}

void UAnimStarNetworkWidget::SetStarNetworkConfig(const FAnimStarNetworkConfig& NewConfig)
{
	const bool bGridChanged =
		NetworkConfig.GridColumns != NewConfig.GridColumns ||
		NetworkConfig.GridRows != NewConfig.GridRows ||
		!FMath::IsNearlyEqual(NetworkConfig.CellFillRatio, NewConfig.CellFillRatio, 0.001f) ||
		NetworkConfig.OverscanCells != NewConfig.OverscanCells ||
		NetworkConfig.RandomSeed != NewConfig.RandomSeed;

	NetworkConfig = NewConfig;
	SyncConfigToWorker(bGridChanged);
}

void UAnimStarNetworkWidget::InvalidateAnimPaint()
{
	if (SlateStarWidget.IsValid())
	{
		SlateStarWidget->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

// =========================================================================================
// Worker-Thread Simulation Core (Zero UObject / Slate Calls)
// =========================================================================================

void UAnimStarNetworkWidget::RespawnNodes_Worker(const FAnimStarNetworkConfig& Cfg, FVector2f ViewSize)
{
	const int32 SeedToUse = (Cfg.RandomSeed > 0)
		? Cfg.RandomSeed
		: (SimController.ActiveSeed != 0 ? SimController.ActiveSeed : static_cast<int32>(FPlatformTime::Cycles() & 0x7FFFFFFF));
	SimController.ActiveSeed = SeedToUse;
	RandStream.Initialize(SeedToUse);

	const int32 VisCols = FMath::Clamp(Cfg.GridColumns, 2, 32);
	const int32 VisRows = FMath::Clamp(Cfg.GridRows, 2, 24);
	const int32 Overscan = FMath::Clamp(Cfg.OverscanCells, 0, 3);

	TotalGridCols = VisCols + Overscan * 2;
	TotalGridRows = VisRows + Overscan * 2;

	CellWidth = FMath::Max(24.0f, ViewSize.X / static_cast<float>(VisCols));
	CellHeight = FMath::Max(24.0f, ViewSize.Y / static_cast<float>(VisRows));
	SimOrigin = FVector2f(-Overscan * CellWidth, -Overscan * CellHeight);
	SimExtent = FVector2f(TotalGridCols * CellWidth, TotalGridRows * CellHeight);

	const int32 TotalCells = TotalGridCols * TotalGridRows;
	CellReservations.Init(-1, TotalCells);
	SpatialHead.Init(-1, TotalCells);

	// Shuffle all cell indices and populate CellFillRatio of them (Stratified Jittered Grid)
	TArray<int32> ShuffledCells;
	ShuffledCells.Reserve(TotalCells);
	for (int32 i = 0; i < TotalCells; ++i)
	{
		ShuffledCells.Add(i);
	}
	for (int32 i = TotalCells - 1; i > 0; --i)
	{
		const int32 SwapIdx = RandStream.RandRange(0, i);
		ShuffledCells.Swap(i, SwapIdx);
	}

	const int32 TargetNodeCount = FMath::Clamp(FMath::RoundToInt(static_cast<float>(TotalCells) * Cfg.CellFillRatio), 2, TotalCells);
	Nodes.Reset(TargetNodeCount);
	SpatialNext.Init(-1, TargetNodeCount);

	const float MinSpd = FMath::Min(Cfg.MinSpeed, Cfg.MaxSpeed);
	const float MaxSpd = FMath::Max(Cfg.MinSpeed, Cfg.MaxSpeed);
	const float Jitter = FMath::Clamp(Cfg.CellJitter, 0.0f, 1.0f);

	for (int32 n = 0; n < TargetNodeCount; ++n)
	{
		const int32 CellId = ShuffledCells[n];
		const int32 Cx = CellId % TotalGridCols;
		const int32 Cy = CellId / TotalGridCols;

		const float MarginX = 0.5f * (1.0f - Jitter);
		const float MarginY = 0.5f * (1.0f - Jitter);
		const float LocalX = RandStream.FRandRange(MarginX, 1.0f - MarginX);
		const float LocalY = RandStream.FRandRange(MarginY, 1.0f - MarginY);

		FStarNodeState Node;
		Node.Position = SimOrigin + FVector2f((Cx + LocalX) * CellWidth, (Cy + LocalY) * CellHeight);
		Node.CurrentCellX = Cx;
		Node.CurrentCellY = Cy;
		Node.Depth = Cfg.bEnableDepthLayers ? RandStream.FRandRange(Cfg.MinDepthFactor, 1.0f) : 1.0f;
		Node.DesiredSpeed = RandStream.FRandRange(MinSpd, MaxSpd) * (0.65f + 0.35f * Node.Depth);

		const float Angle = RandStream.FRandRange(0.0f, UE_TWO_PI);
		Node.Velocity = FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Node.DesiredSpeed;
		Node.TargetPos = Node.Position;
		Node.TargetCellX = Cx;
		Node.TargetCellY = Cy;

		CellReservations[CellId] = n;
		Nodes.Add(Node);
	}

	// Pick initial momentum-weighted neighbor targets for all nodes
	for (int32 n = 0; n < Nodes.Num(); ++n)
	{
		PickNextTargetCell_Worker(n, Cfg);
	}

	bNeedsRespawn = false;
}

void UAnimStarNetworkWidget::PickNextTargetCell_Worker(int32 NodeIdx, const FAnimStarNetworkConfig& Cfg)
{
	FStarNodeState& Node = Nodes[NodeIdx];
	const int32 TotalCells = TotalGridCols * TotalGridRows;
	if (TotalCells <= 0)
	{
		return;
	}

	// Release previous reservation if owned by this node
	if (Node.TargetCellX >= 0 && Node.TargetCellX < TotalGridCols && Node.TargetCellY >= 0 && Node.TargetCellY < TotalGridRows)
	{
		const int32 OldId = Node.TargetCellY * TotalGridCols + Node.TargetCellX;
		if (CellReservations.IsValidIndex(OldId) && CellReservations[OldId] == NodeIdx)
		{
			CellReservations[OldId] = -1;
		}
	}

	const FVector2f Heading = Node.Velocity.GetSafeNormal();
	const float BiasExp = FMath::Max(0.0f, Cfg.ForwardBiasExponent);
	const float BackWeight = FMath::Max(0.0001f, Cfg.BacktrackWeight);

	int32 CandidateX[8];
	int32 CandidateY[8];
	float CandidateWeight[8];
	int32 NumCandidates = 0;
	float WeightSum = 0.0f;

	for (int32 Dy = -1; Dy <= 1; ++Dy)
	{
		for (int32 Dx = -1; Dx <= 1; ++Dx)
		{
			if (Dx == 0 && Dy == 0)
			{
				continue;
			}

			const int32 Nx = Node.CurrentCellX + Dx;
			const int32 Ny = Node.CurrentCellY + Dy;
			if (Nx < 0 || Nx >= TotalGridCols || Ny < 0 || Ny >= TotalGridRows)
			{
				continue;
			}

			const int32 NId = Ny * TotalGridCols + Nx;
			if (CellReservations[NId] != -1)
			{
				continue;
			}

			const FVector2f Dir = FVector2f(static_cast<float>(Dx), static_cast<float>(Dy)).GetSafeNormal();
			const float Dot = FVector2f::DotProduct(Heading, Dir); // [-1..+1]
			const float Align01 = FMath::Clamp((Dot + 1.0f) * 0.5f, 0.0f, 1.0f);
			const float W = FMath::Pow(Align01, BiasExp) + BackWeight;

			CandidateX[NumCandidates] = Nx;
			CandidateY[NumCandidates] = Ny;
			CandidateWeight[NumCandidates] = W;
			WeightSum += W;
			++NumCandidates;
		}
	}

	if (NumCandidates > 0 && WeightSum > KINDA_SMALL_NUMBER)
	{
		float Pick = RandStream.FRandRange(0.0f, WeightSum);
		int32 Chosen = NumCandidates - 1;
		for (int32 i = 0; i < NumCandidates; ++i)
		{
			Pick -= CandidateWeight[i];
			if (Pick <= 0.0f)
			{
				Chosen = i;
				break;
			}
		}

		const int32 Tx = CandidateX[Chosen];
		const int32 Ty = CandidateY[Chosen];
		const int32 TargetId = Ty * TotalGridCols + Tx;

		CellReservations[TargetId] = NodeIdx;
		Node.TargetCellX = Tx;
		Node.TargetCellY = Ty;

		const float Jitter = FMath::Clamp(Cfg.CellJitter, 0.0f, 1.0f);
		const float Margin = 0.5f * (1.0f - Jitter);
		const float OffX = RandStream.FRandRange(Margin, 1.0f - Margin);
		const float OffY = RandStream.FRandRange(Margin, 1.0f - Margin);
		Node.TargetPos = SimOrigin + FVector2f((Tx + OffX) * CellWidth, (Ty + OffY) * CellHeight);
	}
	else
	{
		// All 8 neighbors are momentarily occupied: drift smoothly along flow field toward current cell center
		Node.TargetCellX = -1;
		Node.TargetCellY = -1;
		Node.TargetPos = Node.Position + Heading * FMath::Min(CellWidth, CellHeight) * 0.5f;
	}
}

void UAnimStarNetworkWidget::BuildTopologyEdges_Worker(
	const FAnimStarNetworkConfig& Cfg,
	FStarNetworkRenderSnapshot& OutSnapshot,
	FVector2f ParallaxOffset)
{
	const int32 NumNodes = Nodes.Num();
	const float ConnR = FMath::Max(10.0f, Cfg.ConnectionRadius);
	const float ConnRSq = ConnR * ConnR;
	const int32 MaxLinks = FMath::Clamp(Cfg.MaxConnectionsPerNode, 1, 16);
	const float HalfThick = FMath::Max(0.2f, Cfg.EdgeThickness * 0.5f);

	const int32 CellSpanX = FMath::CeilToInt(ConnR / FMath::Max(1.0f, CellWidth));
	const int32 CellSpanY = FMath::CeilToInt(ConnR / FMath::Max(1.0f, CellHeight));

	for (FStarNodeState& N : Nodes)
	{
		N.ConnectionCount = 0;
	}

	OutSnapshot.Edges.Reset();
	OutSnapshot.Edges.Reserve(NumNodes * MaxLinks / 2 + Cfg.MouseMaxConnections);

	// 1. Star-to-Star Routes
	for (int32 i = 0; i < NumNodes; ++i)
	{
		const FStarNodeState& A = Nodes[i];
		if (A.ConnectionCount >= MaxLinks)
		{
			continue;
		}

		NeighborScratch.Reset();

		const int32 MinCx = FMath::Max(0, A.CurrentCellX - CellSpanX);
		const int32 MaxCx = FMath::Min(TotalGridCols - 1, A.CurrentCellX + CellSpanX);
		const int32 MinCy = FMath::Max(0, A.CurrentCellY - CellSpanY);
		const int32 MaxCy = FMath::Min(TotalGridRows - 1, A.CurrentCellY + CellSpanY);

		for (int32 Cy = MinCy; Cy <= MaxCy; ++Cy)
		{
			const int32 RowOff = Cy * TotalGridCols;
			for (int32 Cx = MinCx; Cx <= MaxCx; ++Cx)
			{
				for (int32 j = SpatialHead[RowOff + Cx]; j != -1; j = SpatialNext[j])
				{
					if (j <= i)
					{
						continue;
					}
					const float DSq = FVector2f::DistSquared(A.Position, Nodes[j].Position);
					if (DSq < ConnRSq && DSq > 1.0f)
					{
						NeighborScratch.Add({ j, DSq });
					}
				}
			}
		}

		if (NeighborScratch.IsEmpty())
		{
			continue;
		}

		NeighborScratch.Sort([](const FNeighborCandidate& L, const FNeighborCandidate& R)
		{
			return L.DistSq < R.DistSq;
		});

		for (const FNeighborCandidate& Cand : NeighborScratch)
		{
			if (A.ConnectionCount >= MaxLinks)
			{
				break;
			}
			FStarNodeState& B = Nodes[Cand.OtherIndex];
			if (B.ConnectionCount >= MaxLinks)
			{
				continue;
			}

			const float Dist = FMath::Sqrt(Cand.DistSq);
			float AlphaFactor = StarNetworkMath::SmoothStep01(1.0f - (Dist / ConnR));

			// Optional Gabriel Planar Graph filter: no third node C inside circle of diameter AB (zero crossings)
			if (Cfg.TopologyMode == EAnimStarTopologyMode::GabrielPlanar)
			{
				const FVector2f Mid = (A.Position + B.Position) * 0.5f;
				const float HalfRadSq = Cand.DistSq * 0.25f;
				float MinClearanceRatio = 1.0f;
				bool bBlocked = false;

				const int32 GMinCx = FMath::Max(0, FMath::Min(A.CurrentCellX, B.CurrentCellX) - 1);
				const int32 GMaxCx = FMath::Min(TotalGridCols - 1, FMath::Max(A.CurrentCellX, B.CurrentCellX) + 1);
				const int32 GMinCy = FMath::Max(0, FMath::Min(A.CurrentCellY, B.CurrentCellY) - 1);
				const int32 GMaxCy = FMath::Min(TotalGridRows - 1, FMath::Max(A.CurrentCellY, B.CurrentCellY) + 1);

				for (int32 Cy = GMinCy; Cy <= GMaxCy && !bBlocked; ++Cy)
				{
					const int32 RowOff = Cy * TotalGridCols;
					for (int32 Cx = GMinCx; Cx <= GMaxCx && !bBlocked; ++Cx)
					{
						for (int32 k = SpatialHead[RowOff + Cx]; k != -1; k = SpatialNext[k])
						{
							if (k == i || k == Cand.OtherIndex)
							{
								continue;
							}
							const float MidDistSq = FVector2f::DistSquared(Mid, Nodes[k].Position);
							if (MidDistSq < HalfRadSq)
							{
								bBlocked = true;
								break;
							}
							// Smooth continuous fade as a 3rd node approaches the Gabriel circle boundary
							const float Ratio = (MidDistSq - HalfRadSq) / FMath::Max(1.0f, HalfRadSq * 0.35f);
							MinClearanceRatio = FMath::Min(MinClearanceRatio, Ratio);
						}
					}
				}

				if (bBlocked)
				{
					continue;
				}
				AlphaFactor *= StarNetworkMath::SmoothStep01(MinClearanceRatio);
			}

			if (AlphaFactor <= 0.005f)
			{
				continue;
			}

			const float DepthAlphaA = Cfg.bEnableDepthLayers ? A.Depth : 1.0f;
			const float DepthAlphaB = Cfg.bEnableDepthLayers ? B.Depth : 1.0f;

			FLinearColor ColA = Cfg.EdgeColor;
			FLinearColor ColB = Cfg.EdgeColor;
			ColA.A = FMath::Clamp(Cfg.EdgeColor.A * Cfg.EdgeMaxAlpha * AlphaFactor * DepthAlphaA, 0.0f, 1.0f);
			ColB.A = FMath::Clamp(Cfg.EdgeColor.A * Cfg.EdgeMaxAlpha * AlphaFactor * DepthAlphaB, 0.0f, 1.0f);

			const FVector2f PosA = A.Position + ParallaxOffset * (A.Depth - 0.5f);
			const FVector2f PosB = B.Position + ParallaxOffset * (B.Depth - 0.5f);

			OutSnapshot.Edges.Add({ PosA, PosB, HalfThick, ColA.ToFColor(true), ColB.ToFColor(true) });
			++Nodes[i].ConnectionCount;
			++B.ConnectionCount;
		}
	}

	// 2. Mouse Starship Routes
	if (Cfg.bEnableMouseInteraction && bHasMouseInViewport && Cfg.MouseMaxConnections > 0)
	{
		const float MouseR = FMath::Max(10.0f, Cfg.MouseConnectionRadius);
		const float MouseRSq = MouseR * MouseR;
		const float MouseHalfThick = FMath::Max(0.2f, Cfg.MouseEdgeThickness * 0.5f);

		NeighborScratch.Reset();
		for (int32 i = 0; i < NumNodes; ++i)
		{
			const FVector2f RenderPos = Nodes[i].Position + ParallaxOffset * (Nodes[i].Depth - 0.5f);
			const float DSq = FVector2f::DistSquared(SmoothedMousePos, RenderPos);
			if (DSq < MouseRSq && DSq > 1.0f)
			{
				NeighborScratch.Add({ i, DSq });
			}
		}

		NeighborScratch.Sort([](const FNeighborCandidate& L, const FNeighborCandidate& R)
		{
			return L.DistSq < R.DistSq;
		});

		const int32 Limit = FMath::Min(NeighborScratch.Num(), Cfg.MouseMaxConnections);
		for (int32 m = 0; m < Limit; ++m)
		{
			const FNeighborCandidate& Cand = NeighborScratch[m];
			const FStarNodeState& Target = Nodes[Cand.OtherIndex];
			const float Dist = FMath::Sqrt(Cand.DistSq);
			const float Fade = StarNetworkMath::SmoothStep01(1.0f - (Dist / MouseR));

			FLinearColor StartCol = Cfg.MouseEdgeColor;
			FLinearColor EndCol = Cfg.MouseEdgeColor;
			StartCol.A = FMath::Clamp(Cfg.MouseEdgeColor.A * Fade, 0.0f, 1.0f);
			EndCol.A = FMath::Clamp(Cfg.MouseEdgeColor.A * Fade * 0.45f * Target.Depth, 0.0f, 1.0f);

			const FVector2f TargetRenderPos = Target.Position + ParallaxOffset * (Target.Depth - 0.5f);
			OutSnapshot.Edges.Add({ SmoothedMousePos, TargetRenderPos, MouseHalfThick, StartCol.ToFColor(true), EndCol.ToFColor(true) });
		}
	}
}

void UAnimStarNetworkWidget::EvaluateAnimMath_WorkerThread(float DeltaTime)
{
	const FAnimStarNetworkConfig& Cfg = WorkerConfig;
	const FVector2f ViewSize(
		FMath::Max(64.0f, CachedViewportSize.X),
		FMath::Max(64.0f, CachedViewportSize.Y)
	);

	if (bNeedsRespawn || Nodes.IsEmpty())
	{
		RespawnNodes_Worker(Cfg, ViewSize);
	}

	const float ScaledDt = SimController.ConsumeScaledDelta(DeltaTime);
	const float SimTime = SimController.AccumulatedTime;
	const uint32 FlowSeed = static_cast<uint32>(SimController.ActiveSeed) ^ 0x5A3C9E1Du;

	// Smooth virtual starship mouse position
	if (Cfg.bEnableMouseInteraction && bHasMouseInViewport)
	{
		if (!bMouseInitialized)
		{
			SmoothedMousePos = CachedRawMousePos;
			bMouseInitialized = true;
		}
		else
		{
			const float Alpha = 1.0f - FMath::Exp(-FMath::Max(1.0f, Cfg.MouseSmoothingSpeed) * FMath::Clamp(DeltaTime, 0.0f, 0.05f));
			SmoothedMousePos = FMath::Lerp(SmoothedMousePos, CachedRawMousePos, Alpha);
		}
	}

	const int32 NumNodes = Nodes.Num();
	const int32 TotalCells = TotalGridCols * TotalGridRows;
	if (NumNodes == 0 || TotalCells <= 0)
	{
		return;
	}

	// Rebuild O(N) Spatial Hash Linked List
	for (int32 c = 0; c < TotalCells; ++c)
	{
		SpatialHead[c] = -1;
	}
	for (int32 i = 0; i < NumNodes; ++i)
	{
		FStarNodeState& N = Nodes[i];
		N.CurrentCellX = FMath::Clamp(FMath::FloorToInt((N.Position.X - SimOrigin.X) / CellWidth), 0, TotalGridCols - 1);
		N.CurrentCellY = FMath::Clamp(FMath::FloorToInt((N.Position.Y - SimOrigin.Y) / CellHeight), 0, TotalGridRows - 1);
		const int32 CellId = N.CurrentCellY * TotalGridCols + N.CurrentCellX;
		SpatialNext[i] = SpatialHead[CellId];
		SpatialHead[CellId] = i;
	}

	// Physics Integration Step
	if (ScaledDt > KINDA_SMALL_NUMBER)
	{
		const float RepelR = FMath::Max(0.0f, Cfg.RepulsionRadius);
		const float RepelRSq = RepelR * RepelR;
		const float ArrivalR = FMath::Min(CellWidth, CellHeight) * FMath::Clamp(Cfg.ArrivalRadiusFraction, 0.1f, 0.9f);
		const float ArrivalRSq = ArrivalR * ArrivalR;
		const float MaxTurnRad = FMath::DegreesToRadians(FMath::Max(5.0f, Cfg.MaxTurnRateDegPerSec)) * ScaledDt;
		const float MinSpd = FMath::Min(Cfg.MinSpeed, Cfg.MaxSpeed);
		const float MaxSpd = FMath::Max(Cfg.MinSpeed, Cfg.MaxSpeed);
		const float MouseForceRSq = Cfg.MouseForceRadius * Cfg.MouseForceRadius;

		const FVector2f SimMax = SimOrigin + SimExtent;
		const float SoftMarginX = CellWidth * 0.85f;
		const float SoftMarginY = CellHeight * 0.85f;

		for (int32 i = 0; i < NumNodes; ++i)
		{
			FStarNodeState& Node = Nodes[i];

			// 1. Fly-by Waypoint: claim next momentum-weighted neighbor cell before reaching target
			const FVector2f ToTarget = Node.TargetPos - Node.Position;
			if (ToTarget.SizeSquared() < ArrivalRSq || Node.TargetCellX < 0)
			{
				PickNextTargetCell_Worker(i, Cfg);
			}

			FVector2f DesiredDir = FVector2f::ZeroVector;

			// Force A: Soft Cell-Seek
			if (Cfg.CellSeekWeight > KINDA_SMALL_NUMBER)
			{
				const FVector2f SeekVec = (Node.TargetPos - Node.Position).GetSafeNormal();
				DesiredDir += SeekVec * Cfg.CellSeekWeight;
			}

			// Force B: 2D Curl Noise Vector Flow Field ("Air Currents")
			if (Cfg.FlowStrength > KINDA_SMALL_NUMBER)
			{
				const FVector2f FlowVec = StarNetworkMath::SampleCurlFlow2D(
					Node.Position.X * Cfg.FlowNoiseScale,
					Node.Position.Y * Cfg.FlowNoiseScale,
					SimTime * Cfg.FlowTimeSpeed,
					FlowSeed
				);
				DesiredDir += FlowVec * Cfg.FlowStrength;
			}

			// Force C: Inter-Node Soft Repulsion + Orbital Swirl (Spatial Hash 3x3)
			if (RepelR > 1.0f && (Cfg.RepulsionStrength > KINDA_SMALL_NUMBER || Cfg.OrbitalSwirlStrength > KINDA_SMALL_NUMBER))
			{
				const int32 MinCx = FMath::Max(0, Node.CurrentCellX - 1);
				const int32 MaxCx = FMath::Min(TotalGridCols - 1, Node.CurrentCellX + 1);
				const int32 MinCy = FMath::Max(0, Node.CurrentCellY - 1);
				const int32 MaxCy = FMath::Min(TotalGridRows - 1, Node.CurrentCellY + 1);

				for (int32 Cy = MinCy; Cy <= MaxCy; ++Cy)
				{
					const int32 RowOff = Cy * TotalGridCols;
					for (int32 Cx = MinCx; Cx <= MaxCx; ++Cx)
					{
						for (int32 j = SpatialHead[RowOff + Cx]; j != -1; j = SpatialNext[j])
						{
							if (j == i)
							{
								continue;
							}
							const FVector2f Diff = Node.Position - Nodes[j].Position;
							const float DSq = Diff.SizeSquared();
							if (DSq < RepelRSq && DSq > 0.01f)
							{
								const float Dist = FMath::Sqrt(DSq);
								const float InvDist = 1.0f / Dist;
								const float Falloff = 1.0f - (Dist / RepelR);
								const float Weight = Falloff * Falloff;

								const FVector2f Away = Diff * InvDist;
								DesiredDir += Away * (Weight * Cfg.RepulsionStrength);

								if (Cfg.OrbitalSwirlStrength > KINDA_SMALL_NUMBER)
								{
									const FVector2f Tangent(-Away.Y, Away.X);
									DesiredDir += Tangent * (Weight * Cfg.OrbitalSwirlStrength);
								}
							}
						}
					}
				}
			}

			// Force D: Optional Mouse Field (GentleRepel / GentleAttract)
			if (Cfg.bEnableMouseInteraction && bHasMouseInViewport &&
				(Cfg.MouseFieldMode == EAnimStarMouseMode::GentleRepel || Cfg.MouseFieldMode == EAnimStarMouseMode::GentleAttract) &&
				MouseForceRSq > 1.0f)
			{
				const FVector2f Diff = Node.Position - SmoothedMousePos;
				const float DSq = Diff.SizeSquared();
				if (DSq < MouseForceRSq && DSq > 1.0f)
				{
					const float Dist = FMath::Sqrt(DSq);
					const float Falloff = 1.0f - (Dist / Cfg.MouseForceRadius);
					const float Sign = (Cfg.MouseFieldMode == EAnimStarMouseMode::GentleRepel) ? 1.0f : -1.0f;
					DesiredDir += (Diff / Dist) * (Falloff * Falloff * Cfg.MouseForceStrength * Sign);
				}
			}

			// Force E: Soft Boundary Curved Return
			if (Cfg.BoundaryMode == EAnimStarBoundaryMode::SoftTurn)
			{
				const float TurnStr = Cfg.BoundaryTurnStrength;
				if (Node.Position.X < SimOrigin.X + SoftMarginX)
				{
					const float T = 1.0f - (Node.Position.X - SimOrigin.X) / SoftMarginX;
					DesiredDir.X += FMath::Clamp(T, 0.0f, 2.0f) * TurnStr;
				}
				else if (Node.Position.X > SimMax.X - SoftMarginX)
				{
					const float T = 1.0f - (SimMax.X - Node.Position.X) / SoftMarginX;
					DesiredDir.X -= FMath::Clamp(T, 0.0f, 2.0f) * TurnStr;
				}

				if (Node.Position.Y < SimOrigin.Y + SoftMarginY)
				{
					const float T = 1.0f - (Node.Position.Y - SimOrigin.Y) / SoftMarginY;
					DesiredDir.Y += FMath::Clamp(T, 0.0f, 2.0f) * TurnStr;
				}
				else if (Node.Position.Y > SimMax.Y - SoftMarginY)
				{
					const float T = 1.0f - (SimMax.Y - Node.Position.Y) / SoftMarginY;
					DesiredDir.Y -= FMath::Clamp(T, 0.0f, 2.0f) * TurnStr;
				}
			}

			// Smoothly rotate heading vector with clamped turn rate (eliminates sharp snaps)
			const float CurAngle = FMath::Atan2(Node.Velocity.Y, Node.Velocity.X);
			float NewAngle = CurAngle;
			if (DesiredDir.SizeSquared() > 1e-5f)
			{
				const float TargetAngle = FMath::Atan2(DesiredDir.Y, DesiredDir.X);
				const float DeltaAngle = FMath::FindDeltaAngleRadians(CurAngle, TargetAngle);
				NewAngle = CurAngle + FMath::Clamp(DeltaAngle, -MaxTurnRad, MaxTurnRad);
			}

			const float DepthSpeedScale = Cfg.bEnableDepthLayers ? (0.65f + 0.35f * Node.Depth) : 1.0f;
			const float TargetSpeed = FMath::Clamp(Node.DesiredSpeed, MinSpd * DepthSpeedScale, MaxSpd * DepthSpeedScale);
			Node.Velocity = FVector2f(FMath::Cos(NewAngle), FMath::Sin(NewAngle)) * TargetSpeed;
			Node.Position += Node.Velocity * ScaledDt;

			// Boundary clamp or toroidal wrap
			if (Cfg.BoundaryMode == EAnimStarBoundaryMode::WrapAround)
			{
				if (Node.Position.X < SimOrigin.X) { Node.Position.X += SimExtent.X; Node.TargetCellX = -1; }
				else if (Node.Position.X > SimMax.X) { Node.Position.X -= SimExtent.X; Node.TargetCellX = -1; }
				if (Node.Position.Y < SimOrigin.Y) { Node.Position.Y += SimExtent.Y; Node.TargetCellY = -1; }
				else if (Node.Position.Y > SimMax.Y) { Node.Position.Y -= SimExtent.Y; Node.TargetCellY = -1; }
			}
			else
			{
				Node.Position.X = FMath::Clamp(Node.Position.X, SimOrigin.X, SimMax.X);
				Node.Position.Y = FMath::Clamp(Node.Position.Y, SimOrigin.Y, SimMax.Y);
			}
		}
	}

	// Compute smooth continuous 2.5D Mouse Depth Parallax offset (works even when cursor is outside widget bounds)
	FVector2f TargetParallax = FVector2f::ZeroVector;
	if (Cfg.bEnableMouseInteraction && Cfg.MouseFieldMode == EAnimStarMouseMode::DepthParallax && Cfg.bEnableDepthLayers)
	{
		TargetParallax = -CachedParallaxNorm * Cfg.MouseParallaxStrength;
	}
	const float ParallaxAlpha = 1.0f - FMath::Exp(-FMath::Max(1.0f, Cfg.MouseSmoothingSpeed) * FMath::Clamp(DeltaTime, 0.0f, 0.05f));
	SmoothedParallaxOffset = FMath::Lerp(SmoothedParallaxOffset, TargetParallax, ParallaxAlpha);
	const FVector2f ParallaxOffset = SmoothedParallaxOffset;

	// Write Double-Buffered Render Snapshot into BackBuffer
	FStarNetworkRenderSnapshot& BackSnap = RenderBuffers[BackBufferIndex];
	BuildTopologyEdges_Worker(Cfg, BackSnap, ParallaxOffset);

	BackSnap.Nodes.Reset(NumNodes);
	const float MinSz = FMath::Min(Cfg.NodeMinSize, Cfg.NodeMaxSize);
	const float MaxSz = FMath::Max(Cfg.NodeMinSize, Cfg.NodeMaxSize);
	const float GlowScale = FMath::Max(1.0f, Cfg.NodeGlowScale);

	for (int32 i = 0; i < NumNodes; ++i)
	{
		const FStarNodeState& N = Nodes[i];
		const float DepthT = Cfg.bEnableDepthLayers
			? FMath::Clamp((N.Depth - Cfg.MinDepthFactor) / FMath::Max(0.01f, 1.0f - Cfg.MinDepthFactor), 0.0f, 1.0f)
			: 1.0f;

		const float HalfSize = FMath::Lerp(MinSz, MaxSz, DepthT) * 0.5f;
		const float GlowHalf = HalfSize * GlowScale;

		FLinearColor CoreCol = Cfg.NodeColor;
		CoreCol.A = FMath::Clamp(Cfg.NodeColor.A * (Cfg.bEnableDepthLayers ? N.Depth : 1.0f), 0.0f, 1.0f);

		FLinearColor GlowCol = Cfg.NodeColor;
		GlowCol.A = FMath::Clamp(Cfg.NodeColor.A * Cfg.NodeGlowAlpha * (Cfg.bEnableDepthLayers ? N.Depth : 1.0f), 0.0f, 1.0f);

		const FVector2f RenderPos = N.Position + ParallaxOffset * (N.Depth - 0.5f);
		BackSnap.Nodes.Add({ RenderPos, HalfSize, GlowHalf, CoreCol.ToFColor(true), GlowCol.ToFColor(true) });
	}
}

bool UAnimStarNetworkWidget::ApplyAnimVisuals_GameThread()
{
	// 1. Publish newly computed BackBuffer to FrontBuffer (O(1) swap, zero allocations)
	Swap(FrontBufferIndex, BackBufferIndex);

	// 2. Refresh live viewport geometry & global mouse cursor (works even underneath Pause Menu buttons!)
	const FGeometry& Geo = GetCachedGeometry();
	const FVector2D LocalSz = Geo.GetLocalSize();
	if (LocalSz.X > 16.0 && LocalSz.Y > 16.0)
	{
		const FVector2f NewSz(static_cast<float>(LocalSz.X), static_cast<float>(LocalSz.Y));
		if (!NewSz.Equals(CachedViewportSize, 8.0f))
		{
			CachedViewportSize = NewSz;
			bNeedsRespawn = true;
		}
	}

	if (NetworkConfig.bEnableMouseInteraction && FSlateApplication::IsInitialized() && Geo.GetLocalSize().X > 16.0)
	{
		const FVector2D AbsCursor = FSlateApplication::Get().GetCursorPos();
		const FVector2D LocalCursor = Geo.AbsoluteToLocal(AbsCursor);
		const bool bInside = (LocalCursor.X >= -60.0 && LocalCursor.Y >= -60.0 &&
		                      LocalCursor.X <= LocalSz.X + 60.0 && LocalCursor.Y <= LocalSz.Y + 60.0);
		bHasMouseInViewport = bInside;
		if (bInside)
		{
			CachedRawMousePos = FVector2f(static_cast<float>(LocalCursor.X), static_cast<float>(LocalCursor.Y));
		}

		// Normalized parallax vector relative to widget center across the whole viewport/window (clamped to [-1..1])
		const FVector2D HalfRef(FMath::Max(LocalSz.X * 0.5, 400.0), FMath::Max(LocalSz.Y * 0.5, 300.0));
		const FVector2D Center = LocalSz * 0.5;
		CachedParallaxNorm = FVector2f(
			FMath::Clamp(static_cast<float>((LocalCursor.X - Center.X) / HalfRef.X), -1.0f, 1.0f),
			FMath::Clamp(static_cast<float>((LocalCursor.Y - Center.Y) / HalfRef.Y), -1.0f, 1.0f)
		);
	}
	else
	{
		bHasMouseInViewport = false;
		CachedParallaxNorm = FVector2f::ZeroVector;
	}

	InvalidateAnimPaint();
	return SimController.bIsRunning && !SimController.bIsPaused;
}

// =========================================================================================
// Theme DataAsset Integration
// =========================================================================================

UUIAnimThemeDataAsset* UAnimStarNetworkWidget::GetResolvedThemeAsset() const
{
	return UUIAnimThemeDataAsset::ResolveTheme(StyleSource, ThemePreset);
}

bool UAnimStarNetworkWidget::ApplyThemeIfActive(bool bPreserveLiveState)
{
	UUIAnimThemeDataAsset* Theme = GetResolvedThemeAsset();
	if (!IsValid(Theme))
	{
		return false;
	}

	NetworkConfig = Theme->StarNetworkConfig;
	return true;
}

void UAnimStarNetworkWidget::RefreshFromTheme()
{
	if (ApplyThemeIfActive(true))
	{
		const bool bGridChanged =
			WorkerConfig.GridColumns != NetworkConfig.GridColumns ||
			WorkerConfig.GridRows != NetworkConfig.GridRows ||
			!FMath::IsNearlyEqual(WorkerConfig.CellFillRatio, NetworkConfig.CellFillRatio, 0.001f) ||
			WorkerConfig.OverscanCells != NetworkConfig.OverscanCells;

		SyncConfigToWorker(bGridChanged);
		InvalidateAnimPaint();
	}
}

void UAnimStarNetworkWidget::CopyActiveThemeToLocal()
{
	if (ApplyThemeIfActive(false))
	{
		Modify();
		SyncConfigToWorker(false);
	}
}

#if WITH_EDITOR
const FText UAnimStarNetworkWidget::GetPaletteCategory()
{
	return LOCTEXT("ReactiveUIPaletteCategory", "Reactive UI");
}

void UAnimStarNetworkWidget::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	for (TObjectIterator<UAnimStarNetworkWidget> It; It; ++It)
	{
		UAnimStarNetworkWidget* Instance = *It;
		if (!IsValid(Instance) || Instance->GetClass() != GetClass() || !Instance->IsDesignTime())
		{
			continue;
		}
		if (Instance != this && Instance->GetFName() != GetFName())
		{
			continue;
		}

		Instance->StyleSource = StyleSource;
		Instance->ThemePreset = ThemePreset;
		Instance->NetworkConfig = NetworkConfig;
		Instance->SynchronizeProperties();
	}
}
#endif

#undef LOCTEXT_NAMESPACE
