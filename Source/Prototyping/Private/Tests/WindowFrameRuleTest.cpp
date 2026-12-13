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
	return true;
}
