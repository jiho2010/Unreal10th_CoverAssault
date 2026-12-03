#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UI/CAFlowWidget.h"
#include "Components/Image.h"
#include "Components/CanvasPanelSlot.h"
#include "UObject/StrongObjectPtr.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCAOriginalImageLayout,
    "CoverAssault.UI.OriginalImageLayout", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCAOriginalImageLayout::RunTest(const FString&)
{
    // Independent values from the original WidgetTree Brush.ImageSize exports.
    struct FExpected { ECAUIScreen Screen; const TCHAR* Name; FVector2D Size; };
    const FExpected Expected[] = {
        {ECAUIScreen::Start,TEXT("Image_1"),{1241,848}},
        {ECAUIScreen::Manual,TEXT("Image_1"),{1536,1024}},
        {ECAUIScreen::Gameplay,TEXT("Aim"),{1000,1000}},
        {ECAUIScreen::Gameplay,TEXT("BullitImage"),{40,40}},
        {ECAUIScreen::Gameplay,TEXT("Image_2"),{40,40}},
        {ECAUIScreen::Gameplay,TEXT("BullitBar"),{1774,900}},
        {ECAUIScreen::Gameplay,TEXT("Image_0"),{150,100}},
        {ECAUIScreen::Gameplay,TEXT("Image_1"),{1774,887}},
        {ECAUIScreen::Result,TEXT("Image_1"),{500,350}},
    };
    for (ECAUIScreen Screen : {ECAUIScreen::Start,ECAUIScreen::Manual,ECAUIScreen::Gameplay,ECAUIScreen::Result})
    {
        TStrongObjectPtr<UCAFlowWidget> Widget(NewObject<UCAFlowWidget>());
        Widget->Configure(Screen);
        Widget->Initialize();
        const TSharedRef<SWidget> SlateRoot=Widget->TakeWidget();
        Widget->ForceLayoutPrepass();
        if (Screen==ECAUIScreen::Start)
        {
            const auto* Image=Widget->GetWidgetFromName(TEXT("Image_1"));
            const auto* Layout=Image?Cast<UCanvasPanelSlot>(Image->Slot):nullptr;
            TestTrue(TEXT("Original menu includes omitted default right margin 100"),Layout && Layout->GetOffsets()==FMargin(100,50,100,50));
        }
        if (Screen==ECAUIScreen::Gameplay)
        {
            const auto* Bar=Widget->GetWidgetFromName(TEXT("HealthBar"));
            const auto* Layout=Bar?Cast<UCanvasPanelSlot>(Bar->Slot):nullptr;
            TestTrue(TEXT("Original health bar keeps omitted default height 30"),Layout && Layout->GetOffsets()==FMargin(228,992,250,30));
        }
        for (const auto& Row:Expected)
        {
            if (Row.Screen!=Screen) continue;
            UImage* Image=Cast<UImage>(Widget->GetWidgetFromName(FName(Row.Name)));
            if (!TestNotNull(Row.Name,Image)) continue;
            Image->ForceLayoutPrepass();
            TestTrue(FString::Printf(TEXT("%s brush survives Slate creation"),Row.Name),FVector2D(Image->GetBrush().ImageSize).Equals(Row.Size,.01));
            TestTrue(FString::Printf(TEXT("%s Slate desired size matches original"),Row.Name),Image->GetDesiredSize().Equals(Row.Size,.01));
            Image->ReleaseSlateResources(true);
            const TSharedRef<SWidget> RebuiltSlate=Image->TakeWidget();
            Image->ForceLayoutPrepass();
            TestTrue(FString::Printf(TEXT("%s size survives Slate rebuild"),Row.Name),Image->GetDesiredSize().Equals(Row.Size,.01));
        }
    }
    return true;
}
#endif
