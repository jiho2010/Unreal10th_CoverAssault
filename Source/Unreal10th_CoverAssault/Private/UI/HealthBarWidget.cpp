#include "UI/HealthBarWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"

TSharedRef<SWidget> UHealthBarWidget::RebuildWidget()
{
    if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this,TEXT("WidgetTree"),RF_Transient);
    CachedProgressBar = Cast<UProgressBar>(WidgetTree->FindWidget(TEXT("ProgressBar")));
    if (!WidgetTree->RootWidget)
    {
        CachedProgressBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(),TEXT("ProgressBar"));
        WidgetTree->RootWidget = CachedProgressBar;
    }
    if (CachedProgressBar)
    {
        CachedProgressBar->SetFillColorAndOpacity(FillColor);
        CachedProgressBar->SetPercent(HealthPercent);
    }
    return Super::RebuildWidget();
}
void UHealthBarWidget::SetHealth(float Current,float Maximum)
{
    HealthPercent = Maximum>0.f ? FMath::Clamp(Current/Maximum,0.f,1.f) : 0.f;
    if (CachedProgressBar) CachedProgressBar->SetPercent(HealthPercent);
}
void UHealthBarWidget::SetFillColor(FLinearColor Color)
{
    FillColor = Color;
    if (CachedProgressBar) CachedProgressBar->SetFillColorAndOpacity(FillColor);
}
