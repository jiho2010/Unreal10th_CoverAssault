#include "UI/CAHealthBarWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"

TSharedRef<SWidget> UCAHealthBarWidget::RebuildWidget()
{
    if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
    if (!ProgressBar)
    {
        ProgressBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ProgressBar"));
        WidgetTree->RootWidget = ProgressBar;
    }
    ProgressBar->SetFillColorAndOpacity(FillColor);
    ProgressBar->SetPercent(HealthPercent);
    return Super::RebuildWidget();
}

void UCAHealthBarWidget::SetHealth(float Current, float Maximum)
{
    HealthPercent = Maximum > 0.0f ? FMath::Clamp(Current / Maximum, 0.0f, 1.0f) : 0.0f;
    if (ProgressBar) ProgressBar->SetPercent(HealthPercent);
}

void UCAHealthBarWidget::SetFillColor(FLinearColor Color)
{
    FillColor = Color;
    if (ProgressBar) ProgressBar->SetFillColorAndOpacity(FillColor);
}
