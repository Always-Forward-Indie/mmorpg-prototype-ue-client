#include "Misc/AutomationTest.h"
#include "Utils/NetCore/WindowFrameRule.h"

// Window-frame policy: kind predicates + size presets live in FWindowFrameRule.
// Calls production code directly (honest spec, no local re-implementation).

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWindowFrameRuleTest, "MMO.UI.WindowFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FWindowFrameRuleTest::RunTest(const FString& Parameters)
{
	using R = FWindowFrameRule;
	TestTrue(TEXT("modal is modal"), R::IsModal(EWindowKind::Modal));
	TestFalse(TEXT("modeless not modal"), R::IsModal(EWindowKind::Modeless));
	TestFalse(TEXT("popup not modal"), R::IsModal(EWindowKind::Popup));
	TestTrue(TEXT("modal blocks"), R::BlocksWorldInteraction(EWindowKind::Modal));
	TestTrue(TEXT("screen blocks"), R::BlocksWorldInteraction(EWindowKind::Screen));
	TestFalse(TEXT("modeless passes through"), R::BlocksWorldInteraction(EWindowKind::Modeless));
	TestFalse(TEXT("popup passes through"), R::BlocksWorldInteraction(EWindowKind::Popup));
	TestTrue(TEXT("modal esc"), R::ClosesOnEsc(EWindowKind::Modal));
	TestTrue(TEXT("popup esc"), R::ClosesOnEsc(EWindowKind::Popup));
	TestTrue(TEXT("screen esc"), R::ClosesOnEsc(EWindowKind::Screen));
	TestFalse(TEXT("modeless toggled by key"), R::ClosesOnEsc(EWindowKind::Modeless));
	TestTrue(TEXT("modal draggable"), R::IsDraggable(EWindowKind::Modal));
	TestTrue(TEXT("modeless draggable"), R::IsDraggable(EWindowKind::Modeless));
	TestFalse(TEXT("popup not draggable"), R::IsDraggable(EWindowKind::Popup));
	TestFalse(TEXT("screen not draggable"), R::IsDraggable(EWindowKind::Screen));
	TestTrue(TEXT("modal dims"), R::HasDimBackground(EWindowKind::Modal));
	TestTrue(TEXT("screen dims"), R::HasDimBackground(EWindowKind::Screen));
	TestFalse(TEXT("modeless no dim"), R::HasDimBackground(EWindowKind::Modeless));
	TestTrue(TEXT("small preset"), R::DefaultSizeFor(EWindowSizePreset::Small).Equals(FVector2D(480.0f, 360.0f)));
	TestTrue(TEXT("medium preset"), R::DefaultSizeFor(EWindowSizePreset::Medium).Equals(FVector2D(720.0f, 480.0f)));
	TestTrue(TEXT("large preset"), R::DefaultSizeFor(EWindowSizePreset::Large).Equals(FVector2D(1024.0f, 640.0f)));
	TestTrue(TEXT("custom no default"), R::DefaultSizeFor(EWindowSizePreset::Custom).IsZero());
	// Delta-drag no-jump contract: press snapshot plus scaled cursor delta,
	// then viewport clamping. A bare press (zero delta) returns the press
	// position unchanged, so a click without movement never shifts the window.
	TestTrue(TEXT("drag delta scales cursor movement"),
		R::PressDelta(FVector2D(500.0f, 300.0f), FVector2D(520.0f, 310.0f), 1.0f).Equals(FVector2D(20.0f, 10.0f)));
	TestTrue(TEXT("drag bare press keeps position"),
		R::ClampDragPosition(FVector2D(400.0f, 250.0f), FVector2D::ZeroVector,
			FVector2D(1920.0f, 1080.0f), FVector2D(720.0f, 480.0f)).Equals(FVector2D(400.0f, 250.0f)));
	TestTrue(TEXT("drag re-applies without jump"),
		R::ClampDragPosition(FVector2D(400.0f, 250.0f), FVector2D(20.0f, 10.0f),
			FVector2D(1920.0f, 1080.0f), FVector2D(720.0f, 480.0f)).Equals(FVector2D(420.0f, 260.0f)));
	TestTrue(TEXT("drag clamps to viewport"),
		R::ClampDragPosition(FVector2D(1100.0f, 550.0f), FVector2D(200.0f, 100.0f),
			FVector2D(1920.0f, 1080.0f), FVector2D(720.0f, 480.0f)).Equals(FVector2D(1200.0f, 600.0f)));
	// Z bands: modal can never sink under modeless, popups stay on top.
	TestTrue(TEXT("modal band above modeless"),
		R::ZBandBase(EWindowKind::Modal) > R::ZBandBase(EWindowKind::Modeless));
	TestTrue(TEXT("popup band topmost"),
		R::ZBandBase(EWindowKind::Popup) > R::ZBandBase(EWindowKind::Modal));
	TestTrue(TEXT("screen shares modal band"),
		R::ZBandBase(EWindowKind::Screen) == R::ZBandBase(EWindowKind::Modal));
	TestTrue(TEXT("band fits windows"), R::ZBandSize() >= 100);
	// Authored spots: center and corners land where the designer expects.
	TestTrue(TEXT("placement center"),
		R::PlacementPosition(FVector2D(1920.0f, 1080.0f), FVector2D(720.0f, 480.0f),
			EWindowPlacement::Center, FVector2D::ZeroVector).Equals(FVector2D(600.0f, 300.0f)));
	TestTrue(TEXT("placement bottom-right with margin"),
		R::PlacementPosition(FVector2D(1920.0f, 1080.0f), FVector2D(720.0f, 480.0f),
			EWindowPlacement::BottomRight, FVector2D(100.0f, 100.0f)).Equals(FVector2D(1100.0f, 500.0f)));
	TestTrue(TEXT("placement top-left"),
		R::PlacementPosition(FVector2D(1920.0f, 1080.0f), FVector2D(720.0f, 480.0f),
			EWindowPlacement::TopLeft, FVector2D::ZeroVector).Equals(FVector2D(0.0f, 0.0f)));
	// Overlap drives the cascade scan.
	TestTrue(TEXT("rects overlap"),
		R::RectsOverlap(FVector2D(0.0f, 0.0f), FVector2D(100.0f, 100.0f),
			FVector2D(50.0f, 50.0f), FVector2D(100.0f, 100.0f)));
	TestFalse(TEXT("rects touching edges do not overlap"),
		R::RectsOverlap(FVector2D(0.0f, 0.0f), FVector2D(100.0f, 100.0f),
			FVector2D(100.0f, 0.0f), FVector2D(100.0f, 100.0f)));
	// Cascade: zero step keeps base, shifts clamp on-screen.
	TestTrue(TEXT("cascade zero keeps base"),
		R::CascadeApply(FVector2D(600.0f, 300.0f), 0,
			FVector2D(1920.0f, 1080.0f), FVector2D(720.0f, 480.0f)).Equals(FVector2D(600.0f, 300.0f)));
	TestTrue(TEXT("cascade one shifts by step"),
		R::CascadeApply(FVector2D(600.0f, 300.0f), 1,
			FVector2D(1920.0f, 1080.0f), FVector2D(720.0f, 480.0f)).Equals(FVector2D(632.0f, 332.0f)));
	// Opt-in dim: theme RGB with alpha scaled by the window opacity.
	TestTrue(TEXT("dim full opacity keeps theme"),
		R::ApplyDimOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f), 1.0f).Equals(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f)));
	TestTrue(TEXT("dim half opacity scales alpha"),
		FMath::IsNearlyEqual(R::ApplyDimOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f), 0.5f).A, 0.25f));
	TestTrue(TEXT("dim alpha clamps at one"),
		FMath::IsNearlyEqual(R::ApplyDimOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f), 2.0f).A, 1.0f));
	return true;
}
