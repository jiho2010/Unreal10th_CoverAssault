#if WITH_EDITOR
#include "UI/FlowWidget.h"
#include "UI/HealthBarWidget.h"
#include "Enemy/DroneFlightComponent.h"
#include "Curves/CurveFloat.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectHash.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"

// Editor-only, idempotent asset bootstrap. Existing designer edits are never rebuilt.
class FCoverAssaultEditorAssets
{
    static void Save(UWidgetBlueprint* BP)
    {
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
        FKismetEditorUtilities::CompileBlueprint(BP);
        FAssetRegistryModule::AssetCreated(BP);
        UPackage* Package=BP->GetOutermost();
        const FString Filename=FPackageName::LongPackageNameToFilename(Package->GetName(),FPackageName::GetAssetPackageExtension());
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename),true);
        FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone; Args.SaveFlags=SAVE_NoError;
        if (!UPackage::SavePackage(Package,BP,*Filename,Args)) UE_LOG(LogTemp,Error,TEXT("Editable widget save failed: %s"),*Filename);
    }
    static UWidgetBlueprint* Create(const TCHAR* Name,UClass* Parent)
    {
        const FString PackageName=FString(TEXT("/Game/CoverAssault/UI/"))+Name;
        if (FPackageName::DoesPackageExist(PackageName)) return nullptr;
        UPackage* Package=CreatePackage(*PackageName);
        UWidgetBlueprint* BP=Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(Parent,Package,FName(Name),BPTYPE_Normal,UWidgetBlueprint::StaticClass(),UWidgetBlueprintGeneratedClass::StaticClass()));
        if (BP && BP->WidgetTree) BP->WidgetTree->Rename(nullptr,GetTransientPackage(),REN_DontCreateRedirectors|REN_NonTransactional);
        return BP;
    }
public:
    static void CreateMissingUI()
    {
        const FString CurvePackage=TEXT("/Game/CoverAssault/Curves/CF_DroneHeight");
        if (!FPackageName::DoesPackageExist(CurvePackage))
        {
            UPackage* Package=CreatePackage(*CurvePackage);
            UCurveFloat* Curve=NewObject<UCurveFloat>(Package,TEXT("CF_DroneHeight"),RF_Public|RF_Standalone);
            Curve->FloatCurve=*GetDefault<UDroneFlightComponent>()->HeightCurve.GetRichCurveConst();
            FAssetRegistryModule::AssetCreated(Curve);
            FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;
            const FString Filename=FPackageName::LongPackageNameToFilename(CurvePackage,FPackageName::GetAssetPackageExtension());
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename),true);
            if (!UPackage::SavePackage(Package,Curve,*Filename,Args)) UE_LOG(LogTemp,Error,TEXT("Editable curve save failed"));
        }
        const TCHAR* Names[]={TEXT("WBP_Start"),TEXT("WBP_Manual"),TEXT("WBP_Gameplay"),TEXT("WBP_Result")};
        const EUIScreen Screens[]={EUIScreen::Start,EUIScreen::Manual,EUIScreen::Gameplay,EUIScreen::Result};
        for (int32 I=0; I<4; ++I)
        {
            UWidgetBlueprint* BP=Create(Names[I],UFlowWidget::StaticClass());
            if (!BP) continue;
            UFlowWidget* Template=NewObject<UFlowWidget>(GetTransientPackage());
            Template->Configure(Screens[I]);
            Template->WidgetTree=NewObject<UWidgetTree>(Template,TEXT("WidgetTree"),RF_Transient);
            Template->BuildOriginalLayout();
            BP->WidgetTree=DuplicateObject<UWidgetTree>(Template->WidgetTree,BP,TEXT("WidgetTree"));
            BP->WidgetTree->ClearFlags(RF_Transient);
            ForEachObjectWithOuter(BP->WidgetTree,[](UObject* Object){Object->ClearFlags(RF_Transient);Object->SetFlags(RF_Transactional);},true);
            Save(BP);
            if (auto* CDO=Cast<UFlowWidget>(BP->GeneratedClass->GetDefaultObject())) CDO->Configure(Screens[I]);
            // Save the screen default after compilation, without rebuilding designer data.
            FSavePackageArgs Args;Args.TopLevelFlags=RF_Public|RF_Standalone;Args.SaveFlags=SAVE_NoError;
            UPackage::SavePackage(BP->GetOutermost(),BP,*FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(),FPackageName::GetAssetPackageExtension()),Args);
        }
        if (UWidgetBlueprint* BP=Create(TEXT("WBP_HealthBar"),UHealthBarWidget::StaticClass()))
        {
            BP->WidgetTree=NewObject<UWidgetTree>(BP,TEXT("WidgetTree"),RF_Transactional);
            auto* Bar=BP->WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(),TEXT("ProgressBar"));
            Bar->SetFillColorAndOpacity(FLinearColor(0.704348f,0.451776f,0.f,1.f));
            BP->WidgetTree->RootWidget=Bar;
            Save(BP);
        }
        UE_LOG(LogTemp,Display,TEXT("COVERASSAULT_EDITABLE_UI_ASSETS_READY"));
    }
};
static FAutoConsoleCommand CreateEditableUI(TEXT("CoverAssault.Editor.CreateEditableUI"),TEXT("Create missing editable UI assets; preserve existing designer changes."),FConsoleCommandDelegate::CreateStatic(&FCoverAssaultEditorAssets::CreateMissingUI));
#endif
