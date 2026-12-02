UCAFlowWidget::UCAFlowWidget(const FObjectInitializer& I):Super(I) {
    SetIsFocusable(true);
    static ConstructorHelpers::FObjectFinder<UTexture2D> A_T_Image(TEXT("/Game/Maps/Textures/T_Image.T_Image")); Textures.Add(TEXT("T_Image"),A_T_Image.Object);
    static ConstructorHelpers::FObjectFinder<UTexture2D> A_T_Menual(TEXT("/Game/Maps/Textures/T_Menual.T_Menual")); Textures.Add(TEXT("T_Menual"),A_T_Menual.Object);
    static ConstructorHelpers::FObjectFinder<UTexture2D> A_T_Aim(TEXT("/Game/Characters/Textures/T_Aim.T_Aim")); Textures.Add(TEXT("T_Aim"),A_T_Aim.Object);
    static ConstructorHelpers::FObjectFinder<UTexture2D> A_T_Bullet(TEXT("/Game/Characters/Textures/T_Bullet.T_Bullet")); Textures.Add(TEXT("T_Bullet"),A_T_Bullet.Object);
    static ConstructorHelpers::FObjectFinder<UTexture2D> A_T_Health(TEXT("/Game/Characters/Textures/T_Health.T_Health")); Textures.Add(TEXT("T_Health"),A_T_Health.Object);
    static ConstructorHelpers::FObjectFinder<UTexture2D> A_T_BullitBar(TEXT("/Game/Characters/Textures/T_BullitBar.T_BullitBar")); Textures.Add(TEXT("T_BullitBar"),A_T_BullitBar.Object);
    static ConstructorHelpers::FObjectFinder<UTexture2D> A_T_Enemy(TEXT("/Game/Characters/Textures/T_Enemy.T_Enemy")); Textures.Add(TEXT("T_Enemy"),A_T_Enemy.Object);
    static ConstructorHelpers::FObjectFinder<UTexture2D> A_T_HealthBar(TEXT("/Game/Characters/Textures/T_HealthBar.T_HealthBar")); Textures.Add(TEXT("T_HealthBar"),A_T_HealthBar.Object);
    static ConstructorHelpers::FObjectFinder<UTexture2D> A_T_DeathEnemy(TEXT("/Game/Maps/Textures/T_DeathEnemy.T_DeathEnemy")); Textures.Add(TEXT("T_DeathEnemy"),A_T_DeathEnemy.Object);
}
void UCAFlowWidget::BuildOriginalLayout() {
    switch (Screen) {
    case ECAUIScreen::Start: {
        auto* N_Manual=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("Manual"));
        auto* N_StartGame=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("StartGame"));
        auto* N_CanvasPanel_39=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("CanvasPanel_39"));
        auto* N_TextBlock_1=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("TextBlock_1"));
        N_TextBlock_1->SetText(FText::FromString(TEXT("조작법")));
        { auto F=N_TextBlock_1->GetFont(); F.Size=30.0; N_TextBlock_1->SetFont(F); }
        N_TextBlock_1->SetColorAndOpacity(FSlateColor(FLinearColor(0.0,0.0,0.0,1.0)));
        N_TextBlock_1->SetJustification(ETextJustify::Center);
        auto* N_TextBlock_0=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("TextBlock_0"));
        N_TextBlock_0->SetText(FText::FromString(TEXT("게임시작")));
        { auto F=N_TextBlock_0->GetFont(); F.Size=30.0; N_TextBlock_0->SetFont(F); }
        N_TextBlock_0->SetColorAndOpacity(FSlateColor(FLinearColor(0.0,0.0,0.0,1.0)));
        N_TextBlock_0->SetJustification(ETextJustify::Center);
        auto* N_Image_0=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_0"));
        N_Image_0->SetColorAndOpacity(FLinearColor(0.0,0.0,0.0,1.0));
        auto* N_Image_1=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_1"));
        N_Image_1->SetBrushFromTexture(Textures.FindRef(TEXT("T_Image")),true);
        { FSlateBrush OriginalBrush=N_Image_1->GetBrush(); OriginalBrush.ImageSize=FVector2f(1241.0f,848.0f); N_Image_1->SetBrush(OriginalBrush); }
        auto* N_TextBlock_2=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("TextBlock_2"));
        N_TextBlock_2->SetText(FText::FromString(TEXT("Cover Assault")));
        { auto F=N_TextBlock_2->GetFont(); F.Size=100.0; N_TextBlock_2->SetFont(F); }
        N_TextBlock_2->SetJustification(ETextJustify::Center);
        WidgetTree->RootWidget=N_CanvasPanel_39;
        N_Manual->AddChild(N_TextBlock_1);
        N_StartGame->AddChild(N_TextBlock_0);
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_Image_0);
          LayoutSlot->SetAnchors(FAnchors(0,0,1.0,1.0));
          LayoutSlot->SetOffsets(FMargin(-36.0,-36.0,-37.573608,-52.588623));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(false);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_Image_1);
          LayoutSlot->SetAnchors(FAnchors(0,0,1.0,1.0));
          LayoutSlot->SetOffsets(FMargin(100.0,50.0,100.0,50.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(true);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_StartGame);
          LayoutSlot->SetAnchors(FAnchors(0,0,1.0,1.0));
          LayoutSlot->SetOffsets(FMargin(1284.0,604.0,442.759766,422.03302));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(true);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_Manual);
          LayoutSlot->SetAnchors(FAnchors(0,0,1.0,1.0));
          LayoutSlot->SetOffsets(FMargin(1308.0,692.0,459.300293,334.03302));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(true);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_TextBlock_2);
          LayoutSlot->SetAnchors(FAnchors(0,0,1.0,1.0));
          LayoutSlot->SetOffsets(FMargin(104.0,56.0,988.093079,868.924927));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(true);
        }
        break; }
    case ECAUIScreen::Manual: {
        auto* N_Back=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("Back"));
        auto* N_CanvasPanel_39=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("CanvasPanel_39"));
        auto* N_TextBlock_0=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("TextBlock_0"));
        N_TextBlock_0->SetText(FText::FromString(TEXT("돌아가기")));
        { auto F=N_TextBlock_0->GetFont(); F.Size=30.0; N_TextBlock_0->SetFont(F); }
        N_TextBlock_0->SetColorAndOpacity(FSlateColor(FLinearColor(0.0,0.0,0.0,1.0)));
        N_TextBlock_0->SetJustification(ETextJustify::Center);
        auto* N_Image_1=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_1"));
        N_Image_1->SetBrushFromTexture(Textures.FindRef(TEXT("T_Menual")),true);
        { FSlateBrush OriginalBrush=N_Image_1->GetBrush(); OriginalBrush.ImageSize=FVector2f(1536.0f,1024.0f); N_Image_1->SetBrush(OriginalBrush); }
        auto* N_Image_0=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_0"));
        N_Image_0->SetColorAndOpacity(FLinearColor(0.0,0.0,0.0,1.0));
        WidgetTree->RootWidget=N_CanvasPanel_39;
        N_Back->AddChild(N_TextBlock_0);
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_Image_0);
          LayoutSlot->SetAnchors(FAnchors(0,0,1.0,1.0));
          LayoutSlot->SetOffsets(FMargin(-36.0,-36.0,-37.573608,-52.588623));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(false);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_Image_1);
          LayoutSlot->SetAnchors(FAnchors(0,0,1.0,1.0));
          LayoutSlot->SetOffsets(FMargin(150.0,100.0,150.0,100.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(false);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_Back);
          LayoutSlot->SetAnchors(FAnchors(1.0,1.0,1.0,1.0));
          LayoutSlot->SetOffsets(FMargin(-237.921875,-89.081055,100.0,40.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(true);
        }
        break; }
    case ECAUIScreen::Gameplay: {
        auto* N_CanvasPanel_28=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("CanvasPanel_28"));
        auto* N_Aim=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Aim"));
        N_Aim->SetBrushFromTexture(Textures.FindRef(TEXT("T_Aim")),true);
        { FSlateBrush OriginalBrush=N_Aim->GetBrush(); OriginalBrush.ImageSize=FVector2f(1000.0f,1000.0f); N_Aim->SetBrush(OriginalBrush); }
        auto* N_Overlay_1=WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(),TEXT("Overlay_1"));
        auto* N_Overlay_0=WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(),TEXT("Overlay_0"));
        auto* N_Overlay_2=WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(),TEXT("Overlay_2"));
        auto* N_HealthBar=WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(),TEXT("HealthBar"));
        auto* N_BulletText=WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),TEXT("BulletText"));
        auto* N_HealthText=WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),TEXT("HealthText"));
        auto* N_PlayerBullet=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("PlayerBullet"));
        N_PlayerBullet->SetText(FText::FromString(TEXT("50")));
        { auto F=N_PlayerBullet->GetFont(); F.Size=40.0; N_PlayerBullet->SetFont(F); }
        auto* N_TextBlock=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("TextBlock"));
        N_TextBlock->SetText(FText::FromString(TEXT(" / ")));
        { auto F=N_TextBlock->GetFont(); F.Size=20.0; N_TextBlock->SetFont(F); }
        auto* N_MaxPlayerBullet=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("MaxPlayerBullet"));
        N_MaxPlayerBullet->SetText(FText::FromString(TEXT("50")));
        { auto F=N_MaxPlayerBullet->GetFont(); F.Size=20.0; N_MaxPlayerBullet->SetFont(F); }
        auto* N_BullitImage=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("BullitImage"));
        N_BullitImage->SetBrushFromTexture(Textures.FindRef(TEXT("T_Bullet")),true);
        { FSlateBrush OriginalBrush=N_BullitImage->GetBrush(); OriginalBrush.ImageSize=FVector2f(40.0f,40.0f); N_BullitImage->SetBrush(OriginalBrush); }
        auto* N_PlayerHealth=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("PlayerHealth"));
        N_PlayerHealth->SetText(FText::FromString(TEXT("100")));
        { auto F=N_PlayerHealth->GetFont(); F.Size=30.0; N_PlayerHealth->SetFont(F); }
        auto* N_TextBlock_288=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("TextBlock_288"));
        N_TextBlock_288->SetText(FText::FromString(TEXT(" / ")));
        { auto F=N_TextBlock_288->GetFont(); F.Size=20.0; N_TextBlock_288->SetFont(F); }
        auto* N_Image_2=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_2"));
        N_Image_2->SetBrushFromTexture(Textures.FindRef(TEXT("T_Health")),true);
        { FSlateBrush OriginalBrush=N_Image_2->GetBrush(); OriginalBrush.ImageSize=FVector2f(40.0f,40.0f); N_Image_2->SetBrush(OriginalBrush); }
        auto* N_MaxPlayerHealth=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("MaxPlayerHealth"));
        N_MaxPlayerHealth->SetText(FText::FromString(TEXT("100")));
        { auto F=N_MaxPlayerHealth->GetFont(); F.Size=20.0; N_MaxPlayerHealth->SetFont(F); }
        auto* N_BullitBar=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("BullitBar"));
        N_BullitBar->SetBrushFromTexture(Textures.FindRef(TEXT("T_BullitBar")),true);
        { FSlateBrush OriginalBrush=N_BullitBar->GetBrush(); OriginalBrush.ImageSize=FVector2f(1774.0f,900.0f); N_BullitBar->SetBrush(OriginalBrush); }
        auto* N_Image_0=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_0"));
        N_Image_0->SetBrushFromTexture(Textures.FindRef(TEXT("T_Enemy")),true);
        { FSlateBrush OriginalBrush=N_Image_0->GetBrush(); OriginalBrush.ImageSize=FVector2f(150.0f,100.0f); N_Image_0->SetBrush(OriginalBrush); }
        auto* N_Image_1=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_1"));
        N_Image_1->SetBrushFromTexture(Textures.FindRef(TEXT("T_HealthBar")),true);
        { FSlateBrush OriginalBrush=N_Image_1->GetBrush(); OriginalBrush.ImageSize=FVector2f(1774.0f,887.0f); N_Image_1->SetBrush(OriginalBrush); }
        auto* N_WBP_PlayerHealthBar=WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(),TEXT("WBP_PlayerHealthBar"));
        N_WBP_PlayerHealthBar->SetPercent(1.0f);
        auto* N_killCount=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("killCount"));
        N_killCount->SetText(FText::FromString(TEXT("0")));
        { auto F=N_killCount->GetFont(); F.Size=30.0; N_killCount->SetFont(F); }
        auto* N_TextBlock_7=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("TextBlock_7"));
        N_TextBlock_7->SetText(FText::FromString(TEXT("PLAYER")));
        WidgetTree->RootWidget=N_CanvasPanel_28;
        { auto* LayoutSlot=N_CanvasPanel_28->AddChildToCanvas(N_Overlay_1);
          LayoutSlot->SetAnchors(FAnchors(1.0,1.0,1.0,1.0));
          LayoutSlot->SetOffsets(FMargin(-610.0,-250.0,610.0,280.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(false);
        }
        { auto* LayoutSlot=N_CanvasPanel_28->AddChildToCanvas(N_Overlay_2);
          LayoutSlot->SetAnchors(FAnchors(0.0,1.0,0.0,1.0));
          LayoutSlot->SetOffsets(FMargin(0.0,-240.0,610.0,280.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(false);
        }
        { auto* LayoutSlot=N_CanvasPanel_28->AddChildToCanvas(N_HealthBar);
          LayoutSlot->SetAnchors(FAnchors(0,0,0,0));
          LayoutSlot->SetOffsets(FMargin(228.0,992.0,250.0,30.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(false);
        }
        { auto* LayoutSlot=N_CanvasPanel_28->AddChildToCanvas(N_Aim);
          LayoutSlot->SetAnchors(FAnchors(0.5,0.5,0.5,0.5));
          LayoutSlot->SetOffsets(FMargin(-100.0,-75.0,200.0,150.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(false);
        }
        { auto* LayoutSlot=N_CanvasPanel_28->AddChildToCanvas(N_Overlay_0);
          LayoutSlot->SetAnchors(FAnchors(0,0,0,0));
          LayoutSlot->SetOffsets(FMargin(1662.769409,0.0,259.993317,134.928253));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(false);
        }
        { auto* LayoutSlot=N_Overlay_1->AddChildToOverlay(N_BullitBar);
        }
        { auto* LayoutSlot=N_Overlay_1->AddChildToOverlay(N_BulletText);
          LayoutSlot->SetPadding(FMargin(85.0,5.0,0,0));
          LayoutSlot->SetVerticalAlignment(VAlign_Center);
        }
        { auto* LayoutSlot=N_Overlay_0->AddChildToOverlay(N_Image_0);
          LayoutSlot->SetVerticalAlignment(VAlign_Center);
        }
        { auto* LayoutSlot=N_Overlay_0->AddChildToOverlay(N_killCount);
          LayoutSlot->SetPadding(FMargin(60.0,0,0,0));
          LayoutSlot->SetHorizontalAlignment(HAlign_Center);
          LayoutSlot->SetVerticalAlignment(VAlign_Center);
        }
        { auto* LayoutSlot=N_Overlay_2->AddChildToOverlay(N_Image_1);
        }
        { auto* LayoutSlot=N_Overlay_2->AddChildToOverlay(N_TextBlock_7);
          LayoutSlot->SetPadding(FMargin(0,0,185.0,50.0));
          LayoutSlot->SetHorizontalAlignment(HAlign_Center);
          LayoutSlot->SetVerticalAlignment(VAlign_Bottom);
        }
        { auto* LayoutSlot=N_Overlay_2->AddChildToOverlay(N_HealthText);
          LayoutSlot->SetPadding(FMargin(50.0,0,0,15.0));
          LayoutSlot->SetHorizontalAlignment(HAlign_Center);
          LayoutSlot->SetVerticalAlignment(VAlign_Center);
        }
        { auto* LayoutSlot=N_HealthBar->AddChildToOverlay(N_WBP_PlayerHealthBar);
          LayoutSlot->SetHorizontalAlignment(HAlign_Fill);
          LayoutSlot->SetVerticalAlignment(VAlign_Fill);
        }
        { auto* LayoutSlot=N_BulletText->AddChildToHorizontalBox(N_BullitImage);
          LayoutSlot->SetHorizontalAlignment(HAlign_Left);
          LayoutSlot->SetVerticalAlignment(VAlign_Center);
        }
        { auto* LayoutSlot=N_BulletText->AddChildToHorizontalBox(N_PlayerBullet);
          LayoutSlot->SetPadding(FMargin(5.0,0,0,0));
          LayoutSlot->SetVerticalAlignment(VAlign_Bottom);
        }
        { auto* LayoutSlot=N_BulletText->AddChildToHorizontalBox(N_TextBlock);
          LayoutSlot->SetVerticalAlignment(VAlign_Bottom);
        }
        { auto* LayoutSlot=N_BulletText->AddChildToHorizontalBox(N_MaxPlayerBullet);
          LayoutSlot->SetVerticalAlignment(VAlign_Bottom);
        }
        { auto* LayoutSlot=N_HealthText->AddChildToHorizontalBox(N_Image_2);
          LayoutSlot->SetHorizontalAlignment(HAlign_Left);
          LayoutSlot->SetVerticalAlignment(VAlign_Center);
        }
        { auto* LayoutSlot=N_HealthText->AddChildToHorizontalBox(N_PlayerHealth);
          LayoutSlot->SetPadding(FMargin(5.0,0,0,0));
          LayoutSlot->SetVerticalAlignment(VAlign_Bottom);
        }
        { auto* LayoutSlot=N_HealthText->AddChildToHorizontalBox(N_TextBlock_288);
          LayoutSlot->SetVerticalAlignment(VAlign_Bottom);
        }
        { auto* LayoutSlot=N_HealthText->AddChildToHorizontalBox(N_MaxPlayerHealth);
          LayoutSlot->SetVerticalAlignment(VAlign_Bottom);
        }
        break; }
    case ECAUIScreen::Result: {
        auto* N_Continue=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("Continue"));
        auto* N_GameOver=WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(),TEXT("GameOver"));
        auto* N_CanvasPanel_39=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("CanvasPanel_39"));
        auto* N_TextBlock_0=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("TextBlock_0"));
        N_TextBlock_0->SetText(FText::FromString(TEXT("다시하기")));
        { auto F=N_TextBlock_0->GetFont(); F.Size=30.0; N_TextBlock_0->SetFont(F); }
        N_TextBlock_0->SetColorAndOpacity(FSlateColor(FLinearColor(0.0,0.0,0.0,1.0)));
        N_TextBlock_0->SetJustification(ETextJustify::Center);
        auto* N_TextBlock_1=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("TextBlock_1"));
        N_TextBlock_1->SetText(FText::FromString(TEXT("게임종료")));
        { auto F=N_TextBlock_1->GetFont(); F.Size=30.0; N_TextBlock_1->SetFont(F); }
        N_TextBlock_1->SetColorAndOpacity(FSlateColor(FLinearColor(0.0,0.0,0.0,1.0)));
        N_TextBlock_1->SetJustification(ETextJustify::Center);
        auto* N_Image_0=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_0"));
        N_Image_0->SetColorAndOpacity(FLinearColor(0.0,0.0,0.0,1.0));
        auto* N_TextBlock_2=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("TextBlock_2"));
        N_TextBlock_2->SetText(FText::FromString(TEXT("GAME OVER")));
        { auto F=N_TextBlock_2->GetFont(); F.Size=100.0; N_TextBlock_2->SetFont(F); }
        N_TextBlock_2->SetJustification(ETextJustify::Center);
        auto* N_Overlay_0=WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(),TEXT("Overlay_0"));
        auto* N_Image_1=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("Image_1"));
        N_Image_1->SetBrushFromTexture(Textures.FindRef(TEXT("T_DeathEnemy")),true);
        { FSlateBrush OriginalBrush=N_Image_1->GetBrush(); OriginalBrush.ImageSize=FVector2f(500.0f,350.0f); N_Image_1->SetBrush(OriginalBrush); }
        auto* N_KillCount=WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("KillCount"));
        N_KillCount->SetText(FText::FromString(TEXT("0")));
        { auto F=N_KillCount->GetFont(); F.Size=40.0; N_KillCount->SetFont(F); }
        WidgetTree->RootWidget=N_CanvasPanel_39;
        N_Continue->AddChild(N_TextBlock_0);
        N_GameOver->AddChild(N_TextBlock_1);
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_Image_0);
          LayoutSlot->SetAnchors(FAnchors(0,0,1.0,1.0));
          LayoutSlot->SetOffsets(FMargin(-24.0,-20.0,-38.462402,-19.999878));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(false);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_Continue);
          LayoutSlot->SetAnchors(FAnchors(0,0,0,0));
          LayoutSlot->SetOffsets(FMargin(1284.0,604.0,100.0,40.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(true);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_GameOver);
          LayoutSlot->SetAnchors(FAnchors(0,0,0,0));
          LayoutSlot->SetOffsets(FMargin(1284.0,688.0,100.0,40.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(true);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_TextBlock_2);
          LayoutSlot->SetAnchors(FAnchors(0.5,0.5,0.5,0.5));
          LayoutSlot->SetOffsets(FMargin(-360.960938,-292.540527,169.0,40.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(true);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_Image_1);
          LayoutSlot->SetAnchors(FAnchors(0,0,0,0));
          LayoutSlot->SetOffsets(FMargin(724.0,444.0,100.0,40.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(true);
        }
        { auto* LayoutSlot=N_CanvasPanel_39->AddChildToCanvas(N_Overlay_0);
          LayoutSlot->SetAnchors(FAnchors(0,0,0,0));
          LayoutSlot->SetOffsets(FMargin(960.0,796.0,100.0,40.0));
          LayoutSlot->SetAlignment(FVector2D(0,0));
          LayoutSlot->SetAutoSize(true);
        }
        { auto* LayoutSlot=N_Overlay_0->AddChildToOverlay(N_KillCount);
        }
        break; }
    }
}
