#include "Hyperdepot.h"
#include "HyperdepotHologram.h"
#include "HyperCosts.h" // the same file as in Hyperbelt, Hyperpipes, Hypermachines and Hyperdrones: change all five
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateImageBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Buildables/FGBuildableSplitterSmart.h"
#include "Buildables/FGBuildableStorage.h"
#include "Buildables/FGCentralStorageContainer.h"
#include "Configuration/ConfigManager.h"
#include "Configuration/Properties/ConfigPropertyBool.h"
#include "Configuration/Properties/ConfigPropertySection.h"
#include "Configuration/Properties/WidgetExtension/CP_Section.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "FGCharacterPlayer.h"
#include "FGCentralStorageSettings.h"
#include "FGCentralStorageSubsystem.h"
#include "FGCrate.h"
#include "FGDroneVehicle.h"
#include "FGFactoryConnectionComponent.h"
#include "FGFreightWagon.h"
#include "FGGameUserSettings.h"
#include "FGInputLibrary.h"
#include "FGInventoryComponent.h"
#include "FGInventoryLibrary.h"
#include "FGPlayerController.h"
#include "FGResearchManager.h"
#include "FGResearchTree.h"
#include "FGResourceSinkSubsystem.h"
#include "FGUnlockSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Input/FGChildInputMappingContext.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "Algo/AllOf.h"
#include "Misc/ScopeExit.h"
#include "Misc/ScopeLock.h"
#include "Internationalization/StringTableRegistry.h"
#include "Modules/ModuleManager.h"
#include "Net/UnrealNetwork.h"
#include "Patching/NativeHookManager.h"
#include "Resources/FGAnyUndefinedDescriptor.h"
#include "Resources/FGConsumableDescriptor.h"
#include "Resources/FGEquipmentDescriptor.h"
#include "Resources/FGNoneDescriptor.h"
#include "Resources/FGOverflowDescriptor.h"
#include "Resources/FGWildCardDescriptor.h"
#include "SessionSettings/SessionSetting.h"
#include "SessionSettings/SessionSettingsManager.h"
#include "Settings/FGUserSetting.h"
#include "Settings/FGUserSettingApplyType.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "UI/FGGameUI.h"
#include "UI/FGInteractWidget.h"
#include "TimerManager.h"
#include "WheeledVehicles/FGWheeledVehicle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogHyperdepot, Log, All);
// Text that make-assets.py puts in assets. Python can only give an asset fixed English or a string table entry,
// so it names these, and they are translated with the rest.
class FHyperdepotModule : public FDefaultGameModuleImpl
{
    virtual void StartupModule() override
    {
        LOCTABLE_NEW("Hyperdepot", "Hyperdepot");
        LOCTABLE_SETSTRING("Hyperdepot", "ResearchTree", "Hyperdepot");
        LOCTABLE_SETSTRING("Hyperdepot", "ResearchTreeBefore", "More out of the Dimensional Depot.");
        LOCTABLE_SETSTRING("Hyperdepot", "ResearchTreeAfter", "Belts in and out of the Dimensional Depot, an uploader that sinks what does not fit, and more room and speed.");
        LOCTABLE_SETSTRING("Hyperdepot", "KeyUpload", "Upload to the Dimensional Depot");
        LOCTABLE_SETSTRING("Hyperdepot", "KeyRestock", "Restock from the Dimensional Depot");
    }
    virtual void ShutdownModule() override { FStringTableRegistry::Get().UnregisterStringTable("Hyperdepot"); }
};
IMPLEMENT_MODULE(FHyperdepotModule, Hyperdepot)

AFGCentralStorageContainer *AHyperdepotUploaderHologram::TargetOf(const FHitResult &Hit) const
{
    // The very class ours is made from; its top is for stacking on.
    AActor *Aimed = Hit.GetActor();
    return IsValid(Aimed) && mBuildClass && Aimed->GetClass() == mBuildClass->GetSuperClass() && Hit.ImpactNormal.Z < .5 ? Cast<AFGCentralStorageContainer>(Aimed) : nullptr;
}
void AHyperdepotUploaderHologram::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHyperdepotUploaderHologram, mUpgradeTarget);
}
bool AHyperdepotUploaderHologram::IsValidHitResult(const FHitResult &Hit) const { return TargetOf(Hit) || Super::IsValidHitResult(Hit); }
bool AHyperdepotUploaderHologram::TryUpgrade(const FHitResult &Hit)
{
    mUpgradeTarget = TargetOf(Hit);
    if (mUpgradeTarget)
        SetActorTransform(mUpgradeTarget->GetActorTransform());
    return mUpgradeTarget != nullptr;
}

namespace
{
// Session settings (pause menu > Mod Savegame Settings), kept in each save. A save that never moved a slider stores nothing
// and plays as vanilla.
enum ESetting : int32
{
    SizeMultiplier,  // the depot's stacks per item, after research, times this
    UploadPercent,   // upload time, after research, as a percentage of the game's; 0 is instant
    FromContainers,  // 1: building, crafting and research also spend from storage containers
    PortKeepPercent, // ports leave this share of an item's limit in the depot
    UploadInventory, // 1: with nothing else to upload, the upload key uploads the player's own inventory
    KeepStacks,      // stacks of each item that leaves on them
    RestockStacks,   // the restock key tops carried items up to at least this many stacks; 0 turns it off
    SettingCount
};
constexpr float DefaultSettings[SettingCount] = {1.f, 100.f, 1.f, 10.f, 1.f, 1.f, 1.f};
constexpr float SettingMin[SettingCount] = {1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f};
constexpr float SettingMax[SettingCount] = {1000.f, 100.f, 1.f, 90.f, 1.f, 10.f, 10.f}; // 1: a checkbox
const TCHAR *const SettingKeys[SettingCount] = {TEXT("Hyperdepot.SizeMultiplier"), TEXT("Hyperdepot.UploadPercent"), TEXT("Hyperdepot.FromContainers"),
                                                TEXT("Hyperdepot.PortKeepPercent"), TEXT("Hyperdepot.UploadInventory"), TEXT("Hyperdepot.KeepStacks"),
                                                TEXT("Hyperdepot.RestockStacks")};
// The game keeps each item's limit as stacks x stack size in an int32: 1,000,000 stacks of 2,000 still fits.
constexpr int64 MaxStacks = 1000000;
// A zero upload time would leave the depot's upload timer with nothing to count; this is instant to the eye.
constexpr float MinUploadSeconds = 0.01f;
float CurrentSettings[SettingCount] = {1.f, 100.f, 1.f, 10.f, 1.f, 1.f, 1.f};

float SettingValue(const FVariant &Value, float Default)
{
    switch (Value.GetType())
    {
    case EVariantTypes::Float: return Value.GetValue<float>();
    case EVariantTypes::Double: return float(Value.GetValue<double>());
    case EVariantTypes::Int32: return float(Value.GetValue<int32>());
    case EVariantTypes::Bool: return Value.GetValue<bool>() ? 1.f : 0.f;
    default: return Default;
    }
}

// A setting from the game mode's options, where SML keeps the save's session settings ("?SessionSettings=Id=Value,...").
float SettingFromOptions(const FString &Options, int32 Index)
{
    const FString Prefix = FString(SettingKeys[Index]) + TEXT("=");
    TArray<FString> Entries;
    UGameplayStatics::ParseOption(Options, USessionSettingsManager::SessionSettingsOption).ParseIntoArray(Entries, TEXT(","));
    for (const FString &Entry : Entries)
        if (Entry.StartsWith(Prefix))
            return SettingValue(USessionSettingsManager::StringToVariant(Entry.RightChop(Prefix.Len())), DefaultSettings[Index]);
    return DefaultSettings[Index];
}

void Store(int32 Index, float Value) { CurrentSettings[Index] = FMath::Clamp(FMath::RoundToFloat(Value), SettingMin[Index], SettingMax[Index]); }

// Has World's depot and its upload buildings pick the settings up (both cache what the unlock subsystem said).
void Refresh(UWorld *World)
{
    if (!World)
        return;
    AFGCentralStorageSubsystem *Depot = AFGCentralStorageSubsystem::Get(World);
    if (Depot && Depot->HasAuthority())
        Depot->UpdateItemStackLimit();
    for (TActorIterator<AFGCentralStorageContainer> It(World); It; ++It)
        It->UpdateTimeToUpload();
    UE_LOG(LogHyperdepot, Display, TEXT("Depot size x%.0f, upload time %.0f%%: %d stacks per item, %.2f s an upload"), CurrentSettings[SizeMultiplier],
           CurrentSettings[UploadPercent], Depot ? Depot->GetCentralStorageItemStackLimit() : -1, Depot ? Depot->GetCentralStorageTimeToUpload() : -1.f);
}

// --- Buildings -----------------------------------------------------------------------------------------------------
const TCHAR *const VanillaFactory = TEXT("/Game/FactoryGame/Buildable/Factory/");
UClass *PortClass = nullptr, *UploaderClass = nullptr;
UClass *Load(const FString &Asset) { return LoadClass<UObject>(nullptr, *FString::Printf(TEXT("/Hyperdepot/%s.%s_C"), *Asset, *Asset)); }
UClass *Vanilla(const TCHAR *Path) { return LoadClass<UObject>(nullptr, *FString::Printf(TEXT("%s%s"), VanillaFactory, Path)); }

void CopyProperty(UClass *Owner, const TCHAR *Name, const UObject *From, UObject *To)
{
    if (const FProperty *Property = Owner->FindPropertyByName(Name))
        Property->CopyCompleteValue_InContainer(To, From);
}

void SetText(UObject *Object, const TCHAR *Name, const FText &Value)
{
    if (const auto *Property = FindFProperty<FTextProperty>(Object->GetClass(), Name))
        Property->SetPropertyValue_InContainer(Object, Value);
}

TArray<FItemAmount> Items(std::initializer_list<TPair<const TCHAR *, int32>> List)
{
    TArray<FItemAmount> Result;
    for (const auto &[Name, Amount] : List)
        if (UClass *Item = LoadClass<UFGItemDescriptor>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/Resource/Parts/%s/Desc_%s.Desc_%s_C"), Name, Name, Name)))
            Result.Add(FItemAmount(Item, Amount));
        else
            UE_LOG(LogHyperdepot, Error, TEXT("No such item: %s; left out of a Hyperdepot cost"), Name);
    return Result;
}

const TCHAR *const CostsKey = TEXT("Hyperdepot.Costs"); // session setting: HyperCosts.h
// The MAM researches, in the tree's order (scripts/make-assets.py). The first keeps the name it had when it was the only one,
// so saves that bought it still have it.
const TCHAR *const Researches[] = {TEXT("Research_Hyperdepot"),      TEXT("Research_HyperdepotPort"),   TEXT("Research_HyperdepotSize1"),
                                   TEXT("Research_HyperdepotSpeed1"), TEXT("Research_HyperdepotSize2"), TEXT("Research_HyperdepotSpeed2")};
struct FUpgrade
{
    const TCHAR *Research, *Unlock, *Property, *Amount;
};
// The game's own depot unlocks, so they add to what its own research gives. None of it is in the save: the game counts them
// again from the bought researches on every load.
const FUpgrade Upgrades[] = {
    {Researches[2], TEXT("ItemLimit"), TEXT("mItemStackLimitIncrease"), TEXT("5")}, // stacks; the game's own research stops at 5
    {Researches[4], TEXT("ItemLimit"), TEXT("mItemStackLimitIncrease"), TEXT("10")},
    // Percent off the 4 s the game starts at. Its own four take 93.75, down to 0.25 s; each of these halves that again.
    {Researches[3], TEXT("UploadSpeed"), TEXT("mUploadSpeedPercentageDecrease"), TEXT("3.125")},
    {Researches[5], TEXT("UploadSpeed"), TEXT("mUploadSpeedPercentageDecrease"), TEXT("1.5625")},
};
constexpr float MostUploadDecrease = 98.4375f; // all six; the game's own cap is the 93.75 its four use up

UFGUnlock *MakeUnlock(const FUpgrade &Upgrade, UObject *Outer)
{
    UClass *Class = LoadClass<UFGUnlock>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/Unlocks/BP_UnlockCentralStorage%s.BP_UnlockCentralStorage%s_C"),
                                                                   Upgrade.Unlock, Upgrade.Unlock));
    const auto *Amount = Class ? FindFProperty<FNumericProperty>(Class, Upgrade.Property) : nullptr;
    if (!Amount)
    {
        UE_LOG(LogHyperdepot, Error, TEXT("The game's %s unlock has changed; %s does nothing"), Upgrade.Unlock, Upgrade.Research);
        return nullptr;
    }
    auto *Unlock = NewObject<UFGUnlock>(Outer, Class);
    Amount->SetNumericPropertyValueFromString(Amount->ContainerPtrToValuePtr<void>(Unlock), Upgrade.Amount);
    return Unlock;
}

void SetUpResearch()
{
    float &Cap = GetMutableDefault<UFGCentralStorageSettings>()->mMaxTimeToUploadPercentageDecrease;
    Cap = FMath::Max(Cap, MostUploadDecrease);
    const FText Names[] = {
        NSLOCTEXT("Hyperdepot", "ResearchUploader", "Hyper Uploader"),
        NSLOCTEXT("Hyperdepot", "ResearchPort", "Hyper Depot Port"),
        NSLOCTEXT("Hyperdepot", "ResearchSize1", "Depot Expansion (+5 stacks)"),
        NSLOCTEXT("Hyperdepot", "ResearchSpeed1", "Upload Upgrade: 480/min"),
        NSLOCTEXT("Hyperdepot", "ResearchSize2", "Depot Expansion (+10 stacks)"),
        NSLOCTEXT("Hyperdepot", "ResearchSpeed2", "Upload Upgrade: 960/min"),
    };
    const FText Descriptions[] = {
        NSLOCTEXT("Hyperdepot", "ResearchUploaderInfo", "Unlocks the Hyper Uploader, which uploads at once and sinks what the Dimensional Depot has no room for."),
        NSLOCTEXT("Hyperdepot", "ResearchPortInfo", "Unlocks the Hyper Depot Port, which sends items out of the Dimensional Depot onto belts."),
        NSLOCTEXT("Hyperdepot", "ResearchSize1Info", "The Dimensional Depot holds 5 more stacks of each item."),
        NSLOCTEXT("Hyperdepot", "ResearchSpeed1Info",
                  "Takes the last 0.25 seconds of upload time down to 0.125. Best after all four of the game's own upload upgrades: without "
                  "them, this alone takes only 0.125 seconds off."),
        NSLOCTEXT("Hyperdepot", "ResearchSize2Info", "The Dimensional Depot holds 10 more stacks of each item."),
        NSLOCTEXT("Hyperdepot", "ResearchSpeed2Info", "Halves the upload time again, from 0.125 to 0.0625 seconds, once every upload upgrade before it is done."),
    };
    // ponytail: costs are a first pass, a step up the game's stages each row; balance once it has been played.
    const TArray<FItemAmount> Costs[] = {
        Items({{TEXT("IronPlateReinforced"), 50}, {TEXT("Rotor"), 50}, {TEXT("Cable"), 200}, {TEXT("ModularFrame"), 10}}),
        Items({{TEXT("ModularFrame"), 50}, {TEXT("Motor"), 50}, {TEXT("SAMFluctuator"), 50}}),
        Items({{TEXT("ModularFrameHeavy"), 50}, {TEXT("Computer"), 50}, {TEXT("SAMFluctuator"), 250}}),
        Items({{TEXT("HighSpeedConnector"), 100}, {TEXT("Computer"), 50}, {TEXT("SAMFluctuator"), 250}}),
        Items({{TEXT("ModularFrameFused"), 50}, {TEXT("ComputerSuper"), 50}, {TEXT("SAMFluctuator"), 500}}),
        Items({{TEXT("MotorLightweight"), 50}, {TEXT("ComputerSuper"), 50}, {TEXT("SAMFluctuator"), 500}}),
    };
    // Nothing past Tier 6, and no SAM.
    const TArray<FItemAmount> Early[] = {
        Items({{TEXT("IronPlateReinforced"), 20}, {TEXT("Rotor"), 20}, {TEXT("Cable"), 100}}),
        Items({{TEXT("ModularFrame"), 20}, {TEXT("Rotor"), 50}, {TEXT("Cable"), 200}}),
        Items({{TEXT("ModularFrame"), 50}, {TEXT("Motor"), 25}, {TEXT("SteelPlate"), 100}}),
        Items({{TEXT("ModularFrame"), 50}, {TEXT("Motor"), 25}, {TEXT("Cable"), 200}}),
        Items({{TEXT("ModularFrameHeavy"), 25}, {TEXT("Motor"), 50}, {TEXT("SteelPlateReinforced"), 100}}),
        Items({{TEXT("ModularFrameHeavy"), 25}, {TEXT("Computer"), 25}, {TEXT("Cable"), 500}}),
    };
    const TCHAR *const Size = TEXT("/Game/FactoryGame/Buildable/Factory/Mam/UI/TXUI_C_Storage_Inventory.TXUI_C_Storage_Inventory");
    const TCHAR *const Speed = TEXT("/Game/FactoryGame/Buildable/Factory/Mam/UI/TXUI_C_Storage_Speed.TXUI_C_Storage_Speed");
    const TCHAR *const Icons[] = {TEXT("/Hyperdepot/Icons/T_HyperdepotUploader_512.T_HyperdepotUploader_512"),
                                  TEXT("/Hyperdepot/Icons/T_HyperdepotPort_512.T_HyperdepotPort_512"), Size, Speed, Size, Speed};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Researches); ++Index)
    {
        UClass *Research = Load(Researches[Index]);
        if (!Research)
        {
            UE_LOG(LogHyperdepot, Error, TEXT("Could not load %s; what it unlocks stays locked"), Researches[Index]);
            continue;
        }
        Research->AddToRoot();
        auto *Defaults = Research->GetDefaultObject<UHyperdepotSchematic>();
        Defaults->Setup(Names[Index], Descriptions[Index], Costs[Index], LoadObject<UTexture2D>(nullptr, Icons[Index], nullptr, LOAD_NoWarn));
        HyperCosts::Add(Research, Early[Index]);
        for (const FUpgrade &Upgrade : Upgrades)
            if (UFGUnlock *Unlock = Upgrade.Research == Researches[Index] ? MakeUnlock(Upgrade, Defaults) : nullptr)
                Defaults->SetUnlock(Unlock);
    }
}

// Names, descriptions, costs and the unlocks onto the generated classes (scripts/make-assets.py).
void SetUp()
{
    SetUpResearch();
    struct FPart
    {
        const TCHAR *Asset, *Research, *VanillaDescriptor;
        FText Name, Description;
        TArray<FItemAmount> Cost, Early;
        UClass **Class;
    };
    const FPart Parts[] = {
        {TEXT("HyperdepotPort"), Researches[1],
         TEXT("CA_SplitterProgrammable/Desc_ConveyorAttachmentSplitterProgrammable.Desc_ConveyorAttachmentSplitterProgrammable_C"),
         NSLOCTEXT("Hyperdepot", "PortName", "Hyper Depot Port"),
         NSLOCTEXT("Hyperdepot", "PortInfo", "Whatever comes in on its input is uploaded to the Dimensional Depot. Each output sends out "
                                             "the items you set for it, as on a Programmable Splitter, taken straight from the depot. It leaves a "
                                             "share of each item in the depot for you; Mod Savegame Settings sets how much."),
         Items({{TEXT("ModularFrame"), 2}, {TEXT("Rotor"), 2}, {TEXT("Cable"), 20}}),
         Items({{TEXT("ModularFrame"), 1}, {TEXT("Rotor"), 1}, {TEXT("Cable"), 10}}), &PortClass},
        {TEXT("HyperdepotUploader"), Researches[0], TEXT("CentralStorage/Desc_CentralStorage.Desc_CentralStorage_C"),
         NSLOCTEXT("Hyperdepot", "UploaderName", "Hyper Uploader"),
         NSLOCTEXT("Hyperdepot", "UploaderInfo", "Uploads to the Dimensional Depot the moment items arrive. Once the depot is full of an "
                                                 "item, the rest goes to the AWESOME Sink for points, so the depot stays topped up and the "
                                                 "belt keeps moving."),
         Items({{TEXT("IronPlateReinforced"), 10}, {TEXT("Rotor"), 5}, {TEXT("Cable"), 50}}),
         Items({{TEXT("IronPlateReinforced"), 5}, {TEXT("Rotor"), 2}, {TEXT("Cable"), 20}}), &UploaderClass},
    };
    for (const FPart &Part : Parts)
    {
        UClass *Buildable = Load(FString(TEXT("Build_")) + Part.Asset), *Descriptor = Load(FString(TEXT("Desc_")) + Part.Asset),
               *Recipe = Load(FString(TEXT("Recipe_")) + Part.Asset), *Research = Load(Part.Research);
        if (!Buildable || !Descriptor || !Recipe)
        {
            UE_LOG(LogHyperdepot, Error, TEXT("Could not load %s; it will not be buildable"), Part.Asset);
            continue;
        }
        // Keep them loaded: an unreferenced Blueprint class is collected between worlds and comes back vanilla.
        for (UClass *Class : {Buildable, Descriptor, Recipe})
            Class->AddToRoot();
        *Part.Class = Buildable;
        if (const auto *Hologram = FindFProperty<FClassProperty>(AFGBuildable::StaticClass(), TEXT("mHologramClass"));
            Hologram && Hologram->GetObjectPropertyValue_InContainer(Buildable->GetDefaultObject()) == AFGStackableStorageHologram::StaticClass())
            Hologram->SetObjectPropertyValue_InContainer(Buildable->GetDefaultObject(), AHyperdepotUploaderHologram::StaticClass());
        SetText(Buildable->GetDefaultObject(), TEXT("mDisplayName"), Part.Name);
        SetText(Buildable->GetDefaultObject(), TEXT("mDescription"), Part.Description);
        Descriptor->GetDefaultObject<UHyperdepotDescriptor>()->Setup(Buildable, Vanilla(Part.VanillaDescriptor), Part.Name, Part.Description);
        Recipe->GetDefaultObject<UHyperdepotRecipe>()->Setup(Descriptor, Part.Cost);
        HyperCosts::Add(Recipe, Part.Early);
        if (auto *Unlock = Research ? Cast<UHyperdepotUnlock>(UFGSchematic::GetUnlocks(Research)[0]) : nullptr)
            Unlock->Add(Recipe);
    }
}

// The shared Hyper build menu tab. Hyperbelt, Hyperpipes and Hyperspawner each define one and each takes the first of these
// that is loaded, so every installed mod lands in the same tab. They don't know Hyperdepot, so ours is last, for when none is.
constexpr float HyperTabPriority = 3.5f; // between Logistics (3) and Organization (4)
const TCHAR *const HyperTabKey = TEXT("HyperTab");
UClass *HyperTab()
{
    for (const TCHAR *Path : {TEXT("/Script/Hyperbelt.HyperbeltHyperCategory"), TEXT("/Script/Hyperpipes.HyperpipesHyperCategory"),
                              TEXT("/Script/Hyperspawner.HyperspawnerHyperCategory")})
        if (UClass *Tab = FindObject<UClass>(nullptr, Path))
            return Tab;
    return UHyperdepotHyperCategory::StaticClass();
}
UConfigPropertyBool *HyperTabSetting(const UGameInstance *Instance)
{
    auto *Manager = Instance ? Instance->GetSubsystem<UConfigManager>() : nullptr;
    auto *Root = Manager ? Manager->GetConfigurationRootSection(FConfigId{TEXT("Hyperdepot"), FString()}) : nullptr;
    auto *Found = Root ? Root->SectionProperties.Find(HyperTabKey) : nullptr;
    return Found ? Cast<UConfigPropertyBool>(*Found) : nullptr;
}

// The Depot Port's state, shared between the factory threads (its tick and its outputs, which run off the game thread)
// and the game thread (AHyperdepotSubsystem::Tick), the only place the depot itself is touched.
using FItem = TSubclassOf<UFGItemDescriptor>;
constexpr int32 Outputs = 3;
// ponytail: a port holds this many of each item it sends, taken from the depot a game tick ahead of its belts. Enough
// for a 30 Hz server to feed belts up to 18,000 a minute; raise it for faster belts.
constexpr int32 PortReserve = 10;
constexpr int32 MaxGrabsPerTick = 32;
struct FPort
{
    TMap<FItem, int32> Reserve;
    TArray<FItem> Sends[Outputs];
    int32 Next[Outputs] = {};
};
FCriticalSection Lock;
TMap<TWeakObjectPtr<const AActor>, FPort> Ports;
// What passed through each Depot Port and Hyper Uploader since the world loaded, for Hypermonitors.
struct FPassed
{
    int64 Items = 0;
    FItem Last;
};
TMap<TWeakObjectPtr<const AActor>, FPassed> Passed;
void CountPassed(const AActor *Building, FItem Item, int32 Count) // under Lock
{
    FPassed &Of = Passed.FindOrAdd(TWeakObjectPtr<const AActor>(Building));
    Of.Items += Count;
    Of.Last = Item;
}
TMap<FItem, int32> Pending; // taken off port inputs, to upload
TSet<FItem> Seen, Refused;  // items ports have taken in; those the depot would not take at the last game tick

bool IsWildcard(const UClass *Item)
{
    return !Item || Item->IsChildOf<UFGWildCardDescriptor>() || Item->IsChildOf<UFGNoneDescriptor>() || Item->IsChildOf<UFGOverflowDescriptor>() ||
           Item->IsChildOf<UFGAnyUndefinedDescriptor>();
}

// The Depot Port opens the Programmable Splitter's own window. Its widgets, and the list entries they show, each carry the
// items to choose from in mDescriptorListObjects; the wildcards come out of those while a port's window is open.
void HideWildcards(UObject *Holder, TSet<UObject *> &Done)
{
    bool bSeen = false;
    Done.Add(Holder, &bSeen);
    const auto *Property = bSeen ? nullptr : FindFProperty<FArrayProperty>(Holder->GetClass(), TEXT("mDescriptorListObjects"));
    const auto *Inner = Property ? CastField<FObjectProperty>(Property->Inner) : nullptr;
    if (!Inner)
        return;
    FScriptArrayHelper Choices(Property, Property->ContainerPtrToValuePtr<void>(Holder));
    for (int32 Index = Choices.Num() - 1; Index >= 0; --Index)
    {
        UObject *Choice = Inner->GetObjectPropertyValue(Choices.GetRawPtr(Index));
        const auto *Descriptor = Choice ? FindFProperty<FClassProperty>(Choice->GetClass(), TEXT("mDescriptor")) : nullptr;
        const UObject *Item = Descriptor ? Descriptor->GetObjectPropertyValue_InContainer(Choice) : nullptr;
        if (Item && IsWildcard(Cast<UClass>(Item)))
            Choices.RemoveValues(Index);
        else if (Choice)
            HideWildcards(Choice, Done);
    }
}

// --- Spending from storage containers ----------------------------------------------------------------------------
// The game counts and spends the depot through two functions, from the build gun, painting, blueprints, the workbench
// and every cost panel: GetNumItemsFromCentralStorage and TryRemoveItemsFromCentralStorage (the depot's own limits use
// neither). Hooked, they count and spend every storage container as well, depot first. The MAM has its own pair.
bool FromContainersOn() { return CurrentSettings[FromContainers] > 0.5f; }
// Our own depot traffic (ports, uploads) leaves containers alone.
thread_local int32 PoolBypass = 0;
struct FPoolBypass
{
    FPoolBypass() { ++PoolBypass; }
    ~FPoolBypass() { --PoolBypass; }
};
TMap<FItem, int32> ClientPool; // clients: the host's totals, sent every second by AHyperdepotSubsystem
TMap<FItem, int32> ServerPool; // server: counted at most once a frame
uint64 ServerPoolFrame = MAX_uint64;
bool InPool(AFGBuildableStorage *Storage) { return Storage && !Storage->IsA<AFGCentralStorageContainer>() && Storage->GetStorageInventory(); }

// ponytail: counts every container's slots each frame a cost is checked; fine for thousands of containers. Keep a
// running total from inventory delegates if a huge save shows it.
const TMap<FItem, int32> &Pool(const UObject *Context)
{
    UWorld *World = Context ? Context->GetWorld() : nullptr;
    if (!World || World->GetNetMode() == NM_Client)
        return ClientPool;
    if (ServerPoolFrame != GFrameCounter)
    {
        ServerPool.Reset();
        for (TActorIterator<AFGBuildableStorage> It(World); It; ++It)
            if (InPool(*It))
            {
                TArray<FInventoryStack> Stacks; // a new one each time: the game adds to what is in it
                It->GetStorageInventory()->GetInventoryStacks(Stacks);
                for (const FInventoryStack &Stack : Stacks)
                    ServerPool.FindOrAdd(Stack.Item.GetItemClass()) += Stack.NumItems;
            }
        ServerPoolFrame = GFrameCounter;
    }
    return ServerPool;
}

int32 TakeFromPool(UWorld *World, FItem Item, int32 Count)
{
    int32 Taken = 0;
    if (World && Count > 0)
        for (TActorIterator<AFGBuildableStorage> It(World); It && Taken < Count; ++It)
            if (InPool(*It))
                if (const int32 Take = FMath::Min(Count - Taken, It->GetStorageInventory()->GetNumItems(Item)); Take > 0)
                {
                    It->GetStorageInventory()->Remove(Item, Take);
                    Taken += Take;
                }
    ServerPoolFrame = MAX_uint64;
    return Taken;
}

// Inventory, then depot (which counts the containers too while the setting is on).
bool CanCover(const UObject *Context, UFGInventoryComponent *Inventory, const TArray<FItemAmount> &Cost)
{
    const AFGCentralStorageSubsystem *Depot = AFGCentralStorageSubsystem::Get(Context->GetWorld());
    for (const FItemAmount &Part : Cost)
        if ((Inventory ? Inventory->GetNumItems(Part.ItemClass) : 0) + (Depot ? Depot->GetNumItemsFromCentralStorage(Part.ItemClass) : 0) < Part.Amount)
            return false;
    return true;
}

void InstallPoolHooks()
{
    SUBSCRIBE_METHOD(AFGCentralStorageSubsystem::GetNumItemsFromCentralStorage, [](auto &Scope, const AFGCentralStorageSubsystem *Self, TSubclassOf<UFGItemDescriptor> Item) {
        if (PoolBypass || !FromContainersOn())
            return;
        Scope.Override(Scope(Self, Item) + Pool(Self).FindRef(Item));
    });
    SUBSCRIBE_METHOD(AFGCentralStorageSubsystem::TryRemoveItemsFromCentralStorage, [](auto &Scope, AFGCentralStorageSubsystem *Self, TSubclassOf<UFGItemDescriptor> Item, int32 Count) {
        if (PoolBypass || !FromContainersOn() || !Self->HasAuthority())
            return;
        int32 Own;
        {
            FPoolBypass Bypass;
            Own = Self->GetNumItemsFromCentralStorage(Item);
        }
        const int32 FromDepot = FMath::Min(Own, Count);
        const int32 Taken = FromDepot > 0 ? Scope(Self, Item, FromDepot) : 0;
        Scope.Override(Taken + TakeFromPool(Self->GetWorld(), Item, Count - Taken));
    });
    // The MAM normally pays from your inventory alone; with the setting on, the depot and containers make up the rest.
    SUBSCRIBE_METHOD(AFGResearchManager::CanAffordResearch, [](auto &Scope, const AFGResearchManager *Self, UFGInventoryComponent *Inventory, TSubclassOf<UFGSchematic> Schematic) {
        if (!FromContainersOn() || Scope(Self, Inventory, Schematic))
            return;
        Scope.Override(CanCover(Self, Inventory, UFGSchematic::GetCost(Schematic)));
    });
}

// --- Uploading from crates, vehicles, containers and the player ----------------------------------------------------
// Look at one and press the upload key (U, rebindable: scripts/make-assets.py), or at none of them for your own inventory.
// The depot takes uploads from any inventory; the game just never offers it these.
const FName UploadKeyName = TEXT("Hyperdepot_Upload");
constexpr float UploadReach = 1000.f; // cm from its bounds; the server's check on what a client asks for
// The game tells every client about each item with a reliable message; a truckload in one tick would overflow the channel and
// drop them. 32 a tick empties it at about 1,000 items a second.
constexpr int32 MaxUploadsPerTick = 32;
UInputAction *UploadAction = nullptr, *RestockAction = nullptr;

// What Player can empty into the depot: crates (death, dismantle), trucks, freight wagons and drones, never their fuel;
// storage containers; and themselves, while alive. Not other players.
UFGInventoryComponent *Cargo(AActor *Target, const AFGCharacterPlayer *Player)
{
    if (Target && Target == Player)
        return CurrentSettings[UploadInventory] > 0.5f && Player->IsAliveAndWell() ? Player->GetInventory() : nullptr;
    if (auto *Storage = Cast<AFGBuildableStorage>(Target); InPool(Storage))
        return Storage->GetStorageInventory();
    if (const auto *Crate = Cast<AFGCrate>(Target))
        return Crate->GetInventory();
    if (const auto *Wheeled = Cast<AFGWheeledVehicle>(Target))
        return Wheeled->GetStorageInventory();
    if (const auto *Wagon = Cast<AFGFreightWagon>(Target))
        return Wagon->GetFreightInventory();
    if (const auto *Drone = Cast<AFGDroneVehicle>(Target))
        return Drone->GetStorageInventory();
    return nullptr;
}

// The game's own rule for uploading by hand: you have an upload slot, so the research is done.
bool MayUpload(const AFGCharacterPlayer *Character)
{
    return Character && Character->GetUploadInventory() && Character->GetUploadInventory()->GetSizeLinear() > 0;
}

// Nothing that would lose something in the depot: no equipment, and no item with a state of its own (ammo loaded, fuel left).
// Inhalers, berries and such are equipment to the game's classes, but stack like any part, so they are fine.
bool IsPlain(const FInventoryItem &Item)
{
    const UClass *Class = Item.GetItemClass();
    return Class && !Item.HasState() && (!Class->IsChildOf<UFGEquipmentDescriptor>() || Class->IsChildOf<UFGConsumableDescriptor>()) &&
           UFGItemDescriptor::GetForm(Item.GetItemClass()) == EResourceForm::RF_SOLID;
}

// The local player's character while our keys and panel apply to it: on foot, no window open.
AFGCharacterPlayer *KeyUser(const UWorld *World)
{
    const auto *Player = Cast<AFGPlayerController>(GEngine->GetFirstLocalPlayerController(World));
    if (!Player || Player->bShowMouseCursor)
        return nullptr;
    // With a gamepad a window need not show the cursor.
    if (UFGGameUI *UI = Player->GetGameUI(); UI && (UI->IsPauseMenuOpen() || UI->GetInteractWidgetStack().ContainsByPredicate([](const UFGInteractWidget *Window) { return Window && Window->mUseMouse; })))
        return nullptr;
    return Cast<AFGCharacterPlayer>(Player->GetPawn());
}

UHyperdepotRemoteCallObject *RemoteOf(const AFGCharacterPlayer *Character)
{
    auto *Player = Character ? Cast<AFGPlayerController>(Character->GetController()) : nullptr;
    return Player ? Player->GetRemoteCallObjectOfClass<UHyperdepotRemoteCallObject>() : nullptr;
}

void LoadKeys()
{
    UploadAction = LoadObject<UInputAction>(nullptr, TEXT("/Hyperdepot/Inputs/IA_HyperdepotUpload.IA_HyperdepotUpload"));
    RestockAction = LoadObject<UInputAction>(nullptr, TEXT("/Hyperdepot/Inputs/IA_HyperdepotRestock.IA_HyperdepotRestock"));
    if (!UploadAction || !RestockAction)
    {
        UE_LOG(LogHyperdepot, Error, TEXT("Could not load the upload and restock keys; they will do nothing"));
        UploadAction = nullptr;
        return;
    }
    UploadAction->AddToRoot();
    RestockAction->AddToRoot();
    // The game looks child key contexts up once, through the asset manager, and skips any whose parent is not loaded at that
    // moment: keep the parent loaded, and add our folder to where the asset manager looks.
    if (UObject *Parent = LoadObject<UFGInputMappingContext>(nullptr, TEXT("/Game/FactoryGame/Inputs/Player/MC_PlayerActions.MC_PlayerActions")))
        Parent->AddToRoot();
    UAssetManager::Get().ScanPathsForPrimaryAssets(TEXT("FGChildInputMappingContext"), {TEXT("/Hyperdepot/Inputs")},
                                                   UFGChildInputMappingContext::StaticClass(), false);
    TMultiMap<TSoftObjectPtr<UFGInputMappingContext>, TSoftObjectPtr<UFGInputMappingContext>> Children;
    UFGInputLibrary::FindAllChildMappingContexts(Children);
    for (const auto &[Parent, Child] : Children)
        if (Child.ToString().StartsWith(TEXT("/Hyperdepot/")))
        {
            TArray<UFGInputMappingContext *> Rebindable;
            UFGInputLibrary::GetPlayerRebindableMappingContexts(Rebindable);
            UE_LOG(LogHyperdepot, Display, TEXT("Upload and restock keys added to %s; %s the key settings"), *Parent.ToString(),
                   Rebindable.Contains(Child.LoadSynchronous()) ? TEXT("in") : TEXT("missing from"));
            return;
        }
    UE_LOG(LogHyperdepot, Error, TEXT("The game does not see the upload and restock keys; they will do nothing"));
}
} // namespace

// Friend of the splitter classes (Config/AccessTransformers.ini): the port replaces their tick and output.
class FHyperdepotHooks
{
  public:
#if HYPERDEPOT_SELFTEST
    // What a belt on that output would be given.
    static UClass *Grab(AFGBuildableSplitterSmart *Port, int32 Output)
    {
        FInventoryItem Out;
        float Offset = 0.f;
        return Port->Factory_GrabOutput_Implementation(Port->mOutputs[Output], Out, Offset, nullptr) ? Out.GetItemClass().Get() : nullptr;
    }
#endif
    static void Install()
    {
        // PayForResearch is private: the MAM's half of spending from containers (InstallPoolHooks has the rest).
        SUBSCRIBE_METHOD(AFGResearchManager::PayForResearch, [](auto &Scope, const AFGResearchManager *Self, UFGInventoryComponent *Inventory, TSubclassOf<UFGSchematic> Schematic) {
            if (!FromContainersOn() || !Inventory)
                return;
            const TArray<FItemAmount> Cost = UFGSchematic::GetCost(Schematic);
            if (Algo::AllOf(Cost, [Inventory](const FItemAmount &Part) { return Inventory->HasItems(Part.ItemClass, Part.Amount); }))
                return; // the game's own way
            AFGCentralStorageSubsystem *Depot = AFGCentralStorageSubsystem::Get(Self->GetWorld());
            if (!Depot || !CanCover(Self, Inventory, Cost))
            {
                Scope.Override(false);
                return;
            }
            for (const FItemAmount &Part : Cost)
            {
                const int32 FromInventory = FMath::Min(Inventory->GetNumItems(Part.ItemClass), Part.Amount);
                if (FromInventory > 0)
                    Inventory->Remove(Part.ItemClass, FromInventory);
                if (Part.Amount > FromInventory)
                    Depot->TryRemoveItemsFromCentralStorage(Part.ItemClass, Part.Amount - FromInventory);
            }
            Scope.Override(true);
        });
        AFGBuildableSplitterSmart *Defaults = GetMutableDefault<AFGBuildableSplitterSmart>();
        // Input: straight into Pending, while the depot has room for the item (else the belt backs up).
        SUBSCRIBE_METHOD_VIRTUAL(AFGBuildableSplitterSmart::Factory_Tick, Defaults, [](auto &Scope, AFGBuildableSplitterSmart *Self, float) {
            if (!PortClass || Self->GetClass() != PortClass)
                return;
            Scope.Cancel();
            for (UFGFactoryConnectionComponent *Input : Self->mInputs)
                for (int32 Grabs = 0; Input && Input->IsConnected() && Grabs < MaxGrabsPerTick; ++Grabs)
                {
                    TArray<FInventoryItem> Next;
                    if (!Input->Factory_PeekOutput(Next) || Next.IsEmpty())
                        break;
                    {
                        FScopeLock Locked(&Lock);
                        if (Refused.Contains(Next[0].GetItemClass()))
                            break;
                        Seen.Add(Next[0].GetItemClass());
                    }
                    FInventoryItem Taken;
                    float Offset = 0.f;
                    if (!Input->Factory_GrabOutput(Taken, Offset))
                        break;
                    FScopeLock Locked(&Lock);
                    Pending.FindOrAdd(Taken.GetItemClass()) += 1;
                    CountPassed(Self, Taken.GetItemClass(), 1);
                }
        });
        // Outputs: from the port's reserve, round the items set for that output.
        SUBSCRIBE_METHOD_VIRTUAL(AFGBuildableSplitterSmart::Factory_GrabOutput_Implementation, Defaults,
                                 [](auto &Scope, AFGBuildableSplitterSmart *Self, UFGFactoryConnectionComponent *Connection, FInventoryItem &Out, float &Offset,
                                    TSubclassOf<UFGItemDescriptor> Type) {
                                     if (!PortClass || Self->GetClass() != PortClass)
                                         return;
                                     const int32 Index = Self->mOutputs.IndexOfByKey(Connection);
                                     FScopeLock Locked(&Lock);
                                     FPort *State = Ports.Find(TWeakObjectPtr<const AActor>(Self));
                                     if (State && Index >= 0 && Index < Outputs)
                                     {
                                         const TArray<FItem> &Sends = State->Sends[Index];
                                         for (int32 Step = 0; Step < Sends.Num(); ++Step)
                                         {
                                             const int32 Pick = (State->Next[Index] + Step) % Sends.Num();
                                             if (!IsWildcard(Type) && Sends[Pick] != Type)
                                                 continue;
                                             int32 *Has = State->Reserve.Find(Sends[Pick]);
                                             if (!Has || *Has <= 0)
                                                 continue;
                                             --*Has;
                                             State->Next[Index] = Pick + 1;
                                             Out = FInventoryItem(Sends[Pick]);
                                             CountPassed(Self, Sends[Pick], 1);
                                             Offset = 0.f;
                                             Scope.Override(true);
                                             return;
                                         }
                                     }
                                     Scope.Override(false);
                                 });
    }
};

UHyperdepotGameInstanceModule::UHyperdepotGameInstanceModule()
{
    bRootModule = true;
    ModConfigurations.Add(UHyperdepotConfig::StaticClass());
}

void UHyperdepotGameInstanceModule::PlaceInMenu()
{
    const UConfigPropertyBool *Setting = HyperTabSetting(GetGameInstance());
    const bool InTab = Setting && Setting->Value;
    for (TObjectIterator<UClass> It; It; ++It)
        if (It->IsChildOf<UHyperdepotDescriptor>())
            It->GetDefaultObject<UHyperdepotDescriptor>()->PlaceInMenu(InTab);
    UE_LOG(LogHyperdepot, Display, TEXT("Build menu: %s (tab %s)"), InTab ? TEXT("Hyper tab") : TEXT("inline"), *GetNameSafe(HyperTab()));
}

void UHyperdepotGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    if (Phase == ELifecyclePhase::CONSTRUCTION)
    {
        // Costs go on in this first phase, before ContentLib's recipe and schematic patches (its Blueprint module applies them in
        // this same phase, and SML runs C++ modules first). Any later and ours would overwrite them.
        SetUp();
    }
    if (Phase == ELifecyclePhase::INITIALIZATION)
    {
        // One slider or checkbox per setting under pause menu > Mod Savegame Settings (and on the new game screen); SML stores
        // them in the save. Registered by Super below.
        const FText Names[SettingCount] = {
            NSLOCTEXT("Hyperdepot", "SizeName", "Dimensional Depot size multiplier"),
            NSLOCTEXT("Hyperdepot", "UploadName", "Dimensional Depot upload time (%)"),
            NSLOCTEXT("Hyperdepot", "ContainersName", "Build, craft and research from storage containers"),
            NSLOCTEXT("Hyperdepot", "PortKeepName", "Hyper Depot Ports leave in the depot (%)"),
            NSLOCTEXT("Hyperdepot", "InventoryName", "Upload key uploads your inventory"),
            NSLOCTEXT("Hyperdepot", "KeepName", "Stacks to keep when uploading your inventory"),
            NSLOCTEXT("Hyperdepot", "RestockName", "Stacks to restock from the depot"),
        };
        const FText Tips[SettingCount] = {
            NSLOCTEXT("Hyperdepot", "SizeTip",
                      "Multiplies how many stacks of each item the depot holds, research included. 1 is the game's own "
                      "limit. Lowering it keeps what is stored, but nothing more uploads until it is back under the limit."),
            NSLOCTEXT("Hyperdepot", "UploadTip",
                      "How long an upload takes, research included, as a percentage of the game's time. 100 is the "
                      "game's own speed, 0 is instant. Applies to you and to Dimensional Depot Uploaders."),
            NSLOCTEXT("Hyperdepot", "ContainersTip",
                      "The build gun, the workbench and the MAM also spend from every storage container, at any "
                      "distance. Your inventory and the Dimensional Depot are spent first; containers cover what is "
                      "missing. Cost panels count what the containers hold."),
            NSLOCTEXT("Hyperdepot", "PortKeepTip",
                      "Hyper Depot Ports stop taking an item once the depot is down to this share of the most it can hold of that "
                      "item, size multiplier included. 0 lets them empty it. Only ports keep to this: you, building and "
                      "crafting can still spend everything."),
            NSLOCTEXT("Hyperdepot", "InventoryTip",
                      "When you are not looking at a crate, vehicle or storage container, the upload key (U unless you changed "
                      "it) uploads your own inventory: only items the Dimensional Depot already holds, and never equipment. "
                      "Press it again to stop. You need an upload slot unlocked, as for uploading by hand."),
            NSLOCTEXT("Hyperdepot", "KeepTip",
                      "How many stacks of each item stay on you when you upload your inventory. 0 uploads them all."),
            NSLOCTEXT("Hyperdepot", "RestockTip",
                      "The restock key (Y unless you changed it) tops up the items you carry from the Dimensional Depot, to at "
                      "least this many stacks of each. If you carry more than that, it fills your last stack. Never equipment. "
                      "0 turns the key off."),
        };
        for (int32 Index = 0; Index < SettingCount; ++Index)
        {
            auto *Setting = NewObject<USMLSessionSetting>(this, *FString::Printf(TEXT("Setting%d"), Index));
            Setting->StrId = SettingKeys[Index];
            Setting->WidgetsToCreate = {FSettingsWidgetLocationDescriptor(UHyperdepotSettingsCategory::StaticClass(),
                                                                          UHyperdepotSettingsCategory::StaticClass(), nullptr, float(Index))};
            Setting->ApplyType = UFGUserSettingApplyType::StaticClass();
            Setting->DisplayName = Names[Index];
            Setting->ToolTip = Tips[Index];
            if (SettingMax[Index] == 1.f)
            {
                auto *CheckBox = NewObject<UFGUserSetting_CheckBox>(Setting);
                CheckBox->DefaultCheckBoxValue = DefaultSettings[Index] > 0.5f;
                Setting->ValueSelector = CheckBox;
            }
            else
            {
                auto *Slider = NewObject<UFGUserSetting_Slider>(Setting);
                Slider->MinValue = Slider->MinDisplayValue = SettingMin[Index];
                Slider->MaxValue = Slider->MaxDisplayValue = SettingMax[Index];
                Slider->MaxFractionalDigits = 0;
                Slider->DefaultSliderValue = DefaultSettings[Index];
                Setting->ValueSelector = Slider;
            }
            SessionSettings.Add(Setting);
        }
        SessionSettings.Add(HyperCosts::Create(this, CostsKey, UHyperdepotSettingsCategory::StaticClass(), float(SettingCount),
            NSLOCTEXT("Hyperdepot", "CostsName", "Research and build costs"),
            NSLOCTEXT("Hyperdepot", "CostsTip", "What this mod's research and buildings cost in this save. Applies straight away.\n\nStandard: the normal costs.\n\nEarly game: "
                                "parts you can make much sooner.\n\nFree: no parts needed. Research is still done in order.\n\nDismantling gives "
                                "back what a building costs at the time, not what you paid."),
            {NSLOCTEXT("Hyperdepot", "CostsStandard", "Standard"), NSLOCTEXT("Hyperdepot", "CostsEarly", "Early game"), NSLOCTEXT("Hyperdepot", "CostsFree", "Free")}));
    }
    Super::DispatchLifecycleEvent(Phase);
    if (Phase == ELifecyclePhase::POST_INITIALIZATION)
    {
        // Every mod's tab class exists by now, so HyperTab() picks the same one in all four.
        if (auto *Tab = HyperTabSetting(GetGameInstance()))
            Tab->OnPropertyValueChanged.AddUniqueDynamic(this, &UHyperdepotGameInstanceModule::PlaceInMenu);
        PlaceInMenu();
    }
    if (Phase != ELifecyclePhase::INITIALIZATION)
        return;
    // Every time a world's game mode starts (the server's; clients get the host's from AHyperdepotSubsystem): this save's
    // settings, before the depot works out its limits in BeginPlay.
    FGameModeEvents::GameModeInitializedEvent.AddWeakLambda(this, [](AGameModeBase *GameMode) {
        for (int32 Index = 0; Index < SettingCount; ++Index)
            Store(Index, SettingFromOptions(GameMode->OptionsString, Index));
    });
    RemoteCallObjects.Add(UHyperdepotRemoteCallObject::StaticClass());
    LoadKeys();
#if !WITH_EDITOR
    FHyperdepotHooks::Install();
    InstallPoolHooks();
    // The game asks the unlock subsystem for both, with research applied; we scale its answer.
    SUBSCRIBE_METHOD(AFGUnlockSubsystem::GetCentralStorageItemStackLimit, [](auto &Scope, const AFGUnlockSubsystem *Self) {
        Scope.Override(int32(FMath::Clamp(int64(Scope(Self)) * int64(CurrentSettings[SizeMultiplier]), int64(1), MaxStacks)));
    });
    SUBSCRIBE_METHOD(AFGUnlockSubsystem::GetCentralStorageTimeToUpload, [](auto &Scope, const AFGUnlockSubsystem *Self) {
        Scope.Override(FMath::Max(Scope(Self) * CurrentSettings[UploadPercent] / 100.f, MinUploadSeconds));
    });
#endif
}

void UHyperdepotDescriptor::Setup(UClass *Buildable, UClass *VanillaDescriptor, const FText &Name, const FText &Description)
{
    mBuildableClass = Buildable;
    mUseDisplayNameAndDescription = true;
    mDisplayName = Name;
    mDescription = Description;
    if (!VanillaDescriptor)
        return;
    for (const TCHAR *Property : {TEXT("mCategory"), TEXT("mSubCategories"), TEXT("mMenuPriority")}) // our icons: scripts/make-assets.py
        CopyProperty(UFGItemDescriptor::StaticClass(), Property, VanillaDescriptor->GetDefaultObject(), this);
    mMenuPriority += 0.01f; // straight after the vanilla building
    InlineCategory = mCategory;
    InlineSubCategories = mSubCategories;
}
void UHyperdepotDescriptor::PlaceInMenu(bool InHyperTab)
{
    if (!InlineCategory)
        return;
    mCategory = InHyperTab ? HyperTab() : InlineCategory.Get();
    if (InHyperTab)
        mSubCategories = {UHyperdepotSubCategory::StaticClass()};
    else
        mSubCategories = InlineSubCategories;
}

UHyperdepotHyperCategory::UHyperdepotHyperCategory()
{
    mDisplayName = NSLOCTEXT("Hyperdepot", "HyperTab", "Hyper");
    mMenuPriority = HyperTabPriority;
    if (auto *Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Hyperdepot/Icons/T_HyperCategory_128.T_HyperCategory_128"), nullptr, LOAD_NoWarn))
        mCategoryIcon = FSlateImageBrush(Texture, FVector2D(128, 128));
}

UHyperdepotConfig::UHyperdepotConfig()
{
    ConfigId = FConfigId{TEXT("Hyperdepot"), FString()};
    DisplayName = NSLOCTEXT("Hyperdepot", "ConfigName", "Hyperdepot");
    Description = NSLOCTEXT("Hyperdepot", "ConfigDescription", "Your own game's preferences; they change nothing for other players.");
    // SML only draws its Blueprint property classes (the native ones draw an empty panel), as Teleport Logistics found.
    static ConstructorHelpers::FClassFinder<UConfigPropertySection> SectionClass(TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertySection"));
    static ConstructorHelpers::FClassFinder<UConfigPropertyBool> BoolClass(TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertyBool"));
    auto *Section = Cast<UConfigPropertySection>(CreateDefaultSubobject(TEXT("RootSection"), UConfigPropertySection::StaticClass(),
                                                                         SectionClass.Succeeded() ? SectionClass.Class.Get() : UConfigPropertySection::StaticClass(), true, false));
    if (auto *Layout = Cast<UCP_Section>(Section))
        Layout->WidgetType = ECP_SectionWidgetType::CPS_Vertical;
    // Owned by the section, not by this: SML copies only what the section owns, and a setting finds its way to SML's save
    // through its owners. As this config's own subobject it changed for the session but was never saved.
    auto *Tab = NewObject<UConfigPropertyBool>(Section, BoolClass.Succeeded() ? BoolClass.Class.Get() : UConfigPropertyBool::StaticClass(),
                                               TEXT("HyperTab"), Section->GetMaskedFlags(RF_PropagateToSubObjects));
    Tab->DisplayName = NSLOCTEXT("Hyperdepot", "HyperTabName", "Show in the Hyper build menu tab");
    Tab->Tooltip = NSLOCTEXT("Hyperdepot", "HyperTabTip",
                             "Off: the Hyper Depot Port and Hyper Uploader sit just after the vanilla buildings they are based on.\n\nOn: they move to "
                             "their own Hyper tab, which the other Hyper mods share when installed.");
    Tab->DefaultValue = Tab->Value = false;
    Section->SectionProperties.Add(HyperTabKey, Tab);
    RootSection = Section;
}

UHyperdepotRecipe::UHyperdepotRecipe()
{
    mManufactoringDuration = 1;
    mProducedIn.Add(TSoftClassPtr<UObject>(FSoftObjectPath(TEXT("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C"))));
}

UHyperdepotSchematic::UHyperdepotSchematic()
{
    mType = ESchematicType::EST_MAM;
    mTimeToComplete = 3.f;
    mUnlocks.Add(CreateDefaultSubobject<UHyperdepotUnlock>(TEXT("Recipes")));
}

void UHyperdepotSchematic::Setup(const FText &Name, const FText &Description, const TArray<FItemAmount> &Cost, UTexture2D *Icon)
{
    mDisplayName = Name;
    mDescription = Description;
    mCost = Cost;
    mSmallSchematicIcon = Icon;
    mSchematicIcon.SetResourceObject(Icon);
    mSchematicIcon.ImageSize = FVector2D(256.f, 256.f);
}

UHyperdepotWorldModule::UHyperdepotWorldModule()
{
    bRootModule = true;
    ModSubsystems.Add(AHyperdepotSubsystem::StaticClass());
}

void UHyperdepotWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    if (Phase == ELifecyclePhase::CONSTRUCTION)
    {
        // Before SML registers this module's content: the MAM tree and its research.
        if (UClass *Tree = Load(TEXT("ResearchTree_Hyperdepot")))
        {
            mResearchTrees.AddUnique(Tree);
            UClass *Depot = Vanilla(TEXT("CentralStorage/Desc_CentralStorage.Desc_CentralStorage_C"));
            if (auto *Brush = FindFProperty<FStructProperty>(UFGResearchTree::StaticClass(), TEXT("mResearchTreeIcon")); Brush && Depot)
            {
                FSlateBrush *Value = Brush->ContainerPtrToValuePtr<FSlateBrush>(Tree->GetDefaultObject());
                Value->SetResourceObject(UFGItemDescriptor::GetBigIcon(Depot));
                Value->ImageSize = FVector2D(256.f, 256.f);
            }
        }
        else
            UE_LOG(LogHyperdepot, Error, TEXT("Could not load the Hyperdepot research tree; nothing can be unlocked"));
        for (const TCHAR *Asset : Researches)
            if (UClass *Research = Load(Asset))
                mSchematics.AddUnique(Research);
    }
    Super::DispatchLifecycleEvent(Phase);
}

// --- The panel under the crosshair -----------------------------------------------------------------------------------
// What the upload and restock keys would do, are doing and did. The look follows Hyperbelt's and Hyperpipes' windows.
namespace
{
FLinearColor Hex(const TCHAR *Value) { return FLinearColor(FColor::FromHex(Value)); }
const FLinearColor TextPrimary = Hex(TEXT("E8E8E8")), FicsitOrange = Hex(TEXT("E8963C"));
FSlateFontInfo Font(float Size, bool bBold = false)
{
    Size *= .9f;
    // The game's composite font, so its weights and language fallbacks resolve.
    static TStrongObjectPtr<UFont> Family(LoadObject<UFont>(nullptr, TEXT("/Game/FactoryGame/Interface/Font/DescriptionText.DescriptionText")));
    return Family.IsValid() ? FSlateFontInfo(Family.Get(), Size, bBold ? TEXT("Bold") : TEXT("Regular"))
                            : FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
}
// How full the bar is, Since seconds into an item that takes Seconds. Filling over and over would flicker when items go up
// faster than about two a second, so then it stays full.
float BarFill(double Since, float Seconds) { return Seconds < .4f ? 1.f : float(FMath::Clamp(Since / Seconds, 0., 1.)); }
// The game's HUD scale option, which moves its own prompt away from the middle too.
float HudScale()
{
    const auto *Options = UFGGameUserSettings::GetFGGameUserSettings();
    return Options ? FMath::Clamp(SettingValue(Options->GetOptionValue(TEXT("FG.HUDScaling"), FVariant(1.f)), 1.f), .2f, 2.f) : 1.f; // its slider's range
}
} // namespace

class SHyperdepotPanel : public SCompoundWidget
{
  public:
    SLATE_BEGIN_ARGS(SHyperdepotPanel) {}
    SLATE_END_ARGS()

    void Construct(const FArguments &)
    {
        static const FProgressBarStyle BarStyle = FProgressBarStyle().SetBackgroundImage(FSlateColorBrush(Hex(TEXT("505050")))).SetFillImage(FSlateColorBrush(FicsitOrange));
        static const FSlateRoundedBoxBrush KeyCap(TextPrimary, 4.f);
        const FSlateBrush *White = FCoreStyle::Get().GetBrush(TEXT("GenericWhiteBox"));
        SetVisibility(EVisibility::Collapsed);
        const auto Row =
            SNew(SHorizontalBox) +
            SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SAssignNew(Icon, SImage).Image(&IconBrush).DesiredSizeOverride(FVector2D(28., 28.))] +
            SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SAssignNew(Note, STextBlock).Font(Font(15)).ColorAndOpacity(TextPrimary).WrapTextAt(Width - 30.f)] +
            // A long name gives way to the rest.
            SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(8.f, 0.f)[SAssignNew(Name, STextBlock).Font(Font(15)).ColorAndOpacity(TextPrimary).OverflowPolicy(ETextOverflowPolicy::Ellipsis)] +
            SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 14.f, 0.f)[SAssignNew(Count, STextBlock).Font(Font(15, true)).ColorAndOpacity(FicsitOrange)] +
            SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)[SAssignNew(KeyBox, SBox).MaxDesiredWidth(110.f)
                [SNew(SBorder).BorderImage(&KeyCap).Padding(FMargin(8.f, 1.f)).HAlign(HAlign_Center)
                     [SAssignNew(Key, STextBlock).Font(Font(14, true)).ColorAndOpacity(Hex(TEXT("202021"))).OverflowPolicy(ETextOverflowPolicy::Ellipsis)]]] +
            SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SAssignNew(Action, STextBlock).Font(Font(15)).ColorAndOpacity(TextPrimary)];
        // Its top stays put 120 below the middle of the screen and it grows down from there: the game's own prompt is one line,
        // 45 below the middle. The offset is inside the lower half, as a slot's own padding would come off both halves.
        ChildSlot
            [SNew(SDPIScaler).DPIScale_Static(&HudScale)[SNew(SVerticalBox) + SVerticalBox::Slot().FillHeight(1.f) +
             SVerticalBox::Slot().FillHeight(1.f)[SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(FMargin(0.f, 120.f, 0.f, 0.f))
                 [SAssignNew(Plate, SBox).MaxDesiredWidth(Width)
                      [SNew(SBorder).BorderImage(White).BorderBackgroundColor(Hex(TEXT("202021")).CopyWithNewOpacity(.94f)).Padding(0.f)
                           [SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(14.f, 7.f)[Row] +
                            SVerticalBox::Slot().AutoHeight()[SAssignNew(Bar, SBox).HeightOverride(4.f)[SAssignNew(Progress, SProgressBar).Style(&BarStyle).BorderPadding(FVector2D::ZeroVector)]]]]]]]];
    }
    void ShowKey(const FText &InKey, const FText &InAction) { Show({}, InKey, InAction, nullptr); }
    void ShowNote(const FText &Text) { Show(Text, {}, {}, nullptr); }
    // Now and Seconds (an item's upload time) are in game time, so the bar waits while the game is paused.
    void ShowUpload(UClass *Item, int32 Uploaded, double Now, float Seconds, const FText &InKey, const FText &InAction)
    {
        if (!Shown || Uploaded != Counted)
            CountedAt = Now;
        Counted = Uploaded;
        // A mixed load at a high rate would flash through its icons.
        const bool bNew = Item != Shown && (!Shown || Now - ShownAt > .3);
        if (bNew)
        {
            ShownAt = Now;
            Name->SetText(UFGItemDescriptor::GetItemName(Item));
            UTexture2D *Texture = UFGItemDescriptor::GetSmallIcon(Item);
            Texture = Texture ? Texture : UFGItemDescriptor::GetBigIcon(Item);
            IconTexture.Reset(Texture); // a brush does not keep it loaded
            IconBrush.SetResourceObject(Texture);
            Icon->InvalidateImage();
        }
        Count->SetText(FText::Format(NSLOCTEXT("Hyperdepot", "PanelCount", "{0} sent"), Uploaded));
        Progress->SetPercent(BarFill(Now - CountedAt, Seconds));
        Show({}, InKey, InAction, bNew ? Item : Shown);
    }

  private:
    static constexpr float Width = 480.f;
    void Show(const FText &InNote, const FText &InKey, const FText &InAction, UClass *Item)
    {
        const auto When = [](bool bShow) { return bShow ? EVisibility::HitTestInvisible : EVisibility::Collapsed; };
        Shown = Item;
        Note->SetText(InNote);
        Key->SetText(InKey);
        Action->SetText(InAction);
        Note->SetVisibility(When(!InNote.IsEmpty()));
        KeyBox->SetVisibility(When(!InKey.IsEmpty()));
        Action->SetVisibility(When(!InAction.IsEmpty()));
        Icon->SetVisibility(When(Item && IconTexture.IsValid()));
        for (const TSharedPtr<SWidget> &Part : {TSharedPtr<SWidget>(Name), TSharedPtr<SWidget>(Count), TSharedPtr<SWidget>(Bar)})
            Part->SetVisibility(When(Item != nullptr));
        Plate->SetWidthOverride(Item ? FOptionalSize(Width) : FOptionalSize()); // steady while the count and name change
        SetVisibility(EVisibility::HitTestInvisible);
    }
    TSharedPtr<SBox> Plate, KeyBox, Bar;
    TSharedPtr<SImage> Icon;
    TSharedPtr<STextBlock> Note, Name, Count, Key, Action;
    TSharedPtr<SProgressBar> Progress;
    TStrongObjectPtr<UTexture2D> IconTexture;
    FSlateBrush IconBrush;
    UClass *Shown = nullptr; // only compared
    int32 Counted = 0;
    double CountedAt = 0., ShownAt = 0.;
};

void UHyperdepotRemoteCallObject::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UHyperdepotRemoteCallObject, Uploading);
    DOREPLIFETIME(UHyperdepotRemoteCallObject, UploadingItem);
    DOREPLIFETIME(UHyperdepotRemoteCallObject, Uploaded);
}

void UHyperdepotRemoteCallObject::Server_ToggleUpload_Implementation(AActor *Target)
{
    const AFGCharacterPlayer *Character = GetOwnerPlayerCharacter();
    // Their own character stops whatever is uploading: a client stops seeing what is being emptied once it is far away.
    if (Uploading && (Target == Uploading || Target == Character))
    {
        Finish(NSLOCTEXT("Hyperdepot", "NoteStopped", "Stopped, nothing uploaded"));
        return;
    }
    if (!MayUpload(Character) || !Cargo(Target, Character) ||
        Target->GetComponentsBoundingBox().ComputeSquaredDistanceToPoint(Character->GetActorLocation()) > FMath::Square(UploadReach))
        return;
    Uploading = Target;
    Progress = 0.f;
    Uploaded = 0;
}

void UHyperdepotRemoteCallObject::Finish(const FText &IfNone)
{
    Uploading = nullptr;
    UploadingItem = nullptr;
    Say(Uploaded > 0 ? FText::Format(NSLOCTEXT("Hyperdepot", "NoteUploaded", "Uploaded {0} {0}|plural(one=item,other=items)"), Uploaded) : IfNone);
}

void UHyperdepotRemoteCallObject::Say(const FText &Text)
{
    Note = Text;
    Client_Note(Text);
}

void UHyperdepotRemoteCallObject::Client_Note_Implementation(const FText &Text)
{
    Note = Text;
    NoteUntil = FPlatformTime::Seconds() + 3.;
}

void UHyperdepotRemoteCallObject::Server_Restock_Implementation()
{
    const AFGCharacterPlayer *Character = GetOwnerPlayerCharacter();
    const int32 Least = int32(CurrentSettings[RestockStacks]);
    if (Least <= 0 || !Character || !Character->IsAliveAndWell())
        return;
    if (Uploading == Character)
        Uploading = nullptr, UploadingItem = nullptr; // it would take them straight back
    UFGInventoryComponent *Inventory = Character->GetInventory();
    TArray<FInventoryStack> Stacks;
    Inventory->GetInventoryStacks(Stacks);
    TMap<FItem, int32> Carried;
    for (const FInventoryStack &Stack : Stacks)
        if (IsPlain(Stack.Item))
            Carried.FindOrAdd(Stack.Item.GetItemClass()) += Stack.NumItems;
    FPoolBypass Bypass; // from the depot only
    int32 Moved = 0;
    for (const auto &[Item, Has] : Carried)
    {
        const int32 StackSize = FMath::Max(1, UFGItemDescriptor::GetStackSize(Item));
        // The game's own way from the depot into an inventory: as many as both allow.
        if (const int32 Short = FMath::Max(Least, FMath::DivideAndRoundUp(Has, StackSize)) * StackSize - Has; Short > 0)
            Moved += UFGInventoryLibrary::MoveItemFromCentralStorage(FItemAmount(Item, Short), Inventory);
    }
    Say(Moved > 0 ? FText::Format(NSLOCTEXT("Hyperdepot", "NoteRestocked", "Restocked {0} {0}|plural(one=item,other=items)"), Moved)
                  : NSLOCTEXT("Hyperdepot", "NoteNoRestock", "Nothing to restock: topped up, full or none left"));
}

void UHyperdepotRemoteCallObject::TickUpload(AFGCentralStorageSubsystem *Depot, float DeltaSeconds)
{
    if (!Uploading && !UploadingItem) // only the item left: what was being emptied is gone
        return;
    // One item per upload time, as one of the player's own upload slots.
    const float Seconds = FMath::Max(Depot->GetCentralStorageTimeToUpload(), MinUploadSeconds);
    Progress = FMath::Min(Progress + DeltaSeconds, Seconds * MaxUploadsPerTick);
    int32 Items = Seconds <= MinUploadSeconds ? MaxUploadsPerTick : FMath::FloorToInt32(Progress / Seconds);
    // Looked up again after every item: an emptied crate destroys itself.
    bool bLeft = false;
    const AFGCharacterPlayer *Character = GetOwnerPlayerCharacter();
    const bool bOwn = Uploading == Character;
    UFGInventoryComponent *Inventory = IsValid(Uploading) ? Cargo(Uploading, Character) : nullptr;
    // From the player only what the depot itself already holds, and not the stacks they keep.
    const auto Spare = [&](const FInventoryItem &Item) {
        const FItem Class = Item.GetItemClass();
        return Depot->GetNumItemsFromCentralStorage(Class) > 0 &&
               Inventory->GetNumItems(Class) > int32(CurrentSettings[KeepStacks]) * UFGItemDescriptor::GetStackSize(Class);
    };
    // Last slot first, so the stacks a player keeps are the first, full ones.
    for (int32 Slot = IsValid(Inventory) ? Inventory->GetSizeLinear() - 1 : -1; Slot >= 0; --Slot)
    {
        FInventoryStack Stack;
        while (IsValid(Uploading) && IsValid(Inventory) && Inventory->GetStackFromIndex(Slot, Stack) && Stack.HasItems() &&
               IsPlain(Stack.Item) && Depot->CanUploadInventoryItemToCentralStorage(Stack.Item) &&
               (!bOwn || Spare(Stack.Item)))
        {
            if (Items <= 0)
            {
                bLeft = true;
                UploadingItem = Stack.Item.GetItemClass();
                break;
            }
            if (!Depot->UploadItemFromInventoryToCentralStorage(Inventory, Slot))
                break;
            --Items;
            Progress = FMath::Max(0.f, Progress - Seconds);
            ++Uploaded;
            ServerPoolFrame = MAX_uint64; // it may have come out of a container
        }
        if (bLeft)
            return;
    }
    Finish(bOwn ? NSLOCTEXT("Hyperdepot", "NoteNothingOwn", "Nothing spare the depot holds and has room for")
                : NSLOCTEXT("Hyperdepot", "NoteNothing", "Nothing to upload: depot full, or only equipment"));
}

#if HYPERDEPOT_SELFTEST
#include "SelfTest.inl"
#endif

AHyperdepotSubsystem::AHyperdepotSubsystem()
{
    ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer_Replicate;
    PrimaryActorTick.bCanEverTick = true;
}

void AHyperdepotSubsystem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHyperdepotSubsystem, Settings);
    DOREPLIFETIME(AHyperdepotSubsystem, PoolTotals);
}

void AHyperdepotSubsystem::BeginPlay()
{
    Super::BeginPlay();
    if (!HasAuthority())
        return;
    if (USessionSettingsManager *Manager = GetWorld()->GetSubsystem<USessionSettingsManager>())
        for (const TCHAR *Key : SettingKeys)
            Manager->SubscribeToOptionUpdate(Key, FOnOptionUpdated::CreateUObject(this, &AHyperdepotSubsystem::OnSetting));
    Settings = TArray<float>(CurrentSettings, SettingCount);
    Scratch = NewObject<UFGInventoryComponent>(this, TEXT("HyperdepotScratch"));
    Scratch->SetIsReplicated(false);
    Scratch->RegisterComponent();
    Scratch->Resize(1);
    // The depot may have begun play first; the game mode had the settings in place already, but say what applies.
    Refresh(GetWorld());
#if HYPERDEPOT_SELFTEST
    static FTimerHandle TestTimer;
    GetWorldTimerManager().SetTimer(TestTimer, FTimerDelegate::CreateWeakLambda(this, [this] { FHyperdepotSelfTest::Run(this); }), 20.f, false);
#endif
}

void AHyperdepotSubsystem::OnSetting(FString Id, FVariant Value)
{
    for (int32 Index = 0; Index < SettingCount; ++Index)
        if (Id == SettingKeys[Index])
            Store(Index, SettingValue(Value, CurrentSettings[Index]));
    // A dragged slider reports many values a second: each change restarts the timer, so a burst applies once.
    GetWorldTimerManager().SetTimer(SettingsTimer, FTimerDelegate::CreateWeakLambda(this, [this] {
        Settings = TArray<float>(CurrentSettings, SettingCount);
        Refresh(GetWorld());
    }), 0.25f, false);
}

void AHyperdepotSubsystem::OnRep_PoolTotals()
{
    ClientPool.Reset();
    for (const FItemAmount &Part : PoolTotals)
        ClientPool.Add(Part.ItemClass, Part.Amount);
}

// Clients: the host's settings.
void AHyperdepotSubsystem::OnRep_Settings()
{
    if (Settings.Num() != SettingCount)
        return;
    for (int32 Index = 0; Index < SettingCount; ++Index)
        Store(Index, Settings[Index]);
    Refresh(GetWorld());
}

void AHyperdepotSubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
    // The port state outlives worlds (it is static); the next world starts clean.
    FScopeLock Locked(&Lock);
    Ports.Reset();
    Passed.Reset();
    Pending.Reset();
    ClientPool.Reset();
    ServerPool.Reset();
    ServerPoolFrame = MAX_uint64;
    if (Panel && GEngine && GEngine->GameViewport)
        GEngine->GameViewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
    Panel.Reset();
    Seen.Reset();
    Refused.Reset();
    Super::EndPlay(Reason);
}

int32 AHyperdepotSubsystem::AddToDepot(AFGCentralStorageSubsystem *Depot, TSubclassOf<UFGItemDescriptor> Item, int32 Count)
{
    // The depot only takes uploads from an inventory slot, so the items go through Scratch's one slot.
    int32 Done = 0;
    const int32 StackSize = FMath::Max(1, UFGItemDescriptor::GetStackSize(Item));
    while (Done < Count)
    {
        const int32 Batch = FMath::Min(Count - Done, StackSize);
        Scratch->AddStackToIndex(0, FInventoryStack(Batch, Item));
        for (int32 Try = 0; Try < Batch && !Scratch->IsIndexEmpty(0); ++Try)
            if (!Depot->UploadItemFromInventoryToCentralStorage(Scratch, 0))
                break;
        FInventoryStack Left;
        const int32 Remaining = Scratch->GetStackFromIndex(0, Left) ? Left.NumItems : 0;
        if (Remaining > 0)
            Scratch->RemoveFromIndex(0, Remaining);
        Done += Batch - Remaining;
        if (Remaining > 0)
            break;
    }
    return Done;
}

void AHyperdepotSubsystem::ReturnAll(AFGCentralStorageSubsystem *Depot)
{
    FPoolBypass Bypass;
    TMap<FItem, int32> Back;
    {
        FScopeLock Locked(&Lock);
        for (auto &[Port, State] : Ports)
        {
            for (const auto &[Item, Count] : State.Reserve)
                Back.FindOrAdd(Item) += Count;
            State.Reserve.Reset();
        }
        for (const auto &[Item, Count] : Pending)
            Back.FindOrAdd(Item) += Count;
        Pending.Reset();
    }
    for (const auto &[Item, Count] : Back)
        GiveBack(Depot, Item, Count);
}

// Into the depot; what it has no room for waits in Pending, as a port's own uploads do.
void AHyperdepotSubsystem::GiveBack(AFGCentralStorageSubsystem *Depot, TSubclassOf<UFGItemDescriptor> Item, int32 Count)
{
    if (const int32 Left = Count - AddToDepot(Depot, Item, Count))
    {
        FScopeLock Locked(&Lock);
        Pending.FindOrAdd(Item) += Left;
    }
}

void AHyperdepotSubsystem::PreSaveGame_Implementation(int32 SaveVersion, int32 GameVersion)
{
    if (AFGCentralStorageSubsystem *Depot = HasAuthority() && Scratch ? AFGCentralStorageSubsystem::Get(GetWorld()) : nullptr)
        ReturnAll(Depot);
    FScopeLock Locked(&Lock);
    Waiting.Reset();
    for (const auto &[Item, Count] : Pending)
        Waiting.Add(FItemAmount(Item, Count));
}

void AHyperdepotSubsystem::PostLoadGame_Implementation(int32 SaveVersion, int32 GameVersion)
{
    FScopeLock Locked(&Lock);
    for (const FItemAmount &Part : Waiting)
        if (Part.ItemClass && Part.Amount > 0) // not an item from a mod that is gone
            Pending.FindOrAdd(Part.ItemClass) += Part.Amount;
}

void AHyperdepotSubsystem::OnUploadKey()
{
    AFGCharacterPlayer *Character = KeyUser(GetWorld());
    auto *Remote = RemoteOf(Character);
    if (!Remote || !MayUpload(Character))
        return;
    Remote->NoteUntil = 0.; // the last key's; this one may bring its own
    AActor *Target = Character->GetBestUsableActor();
    Remote->Server_ToggleUpload(Cargo(Target, Character) ? Target : Character);
}

void AHyperdepotSubsystem::TickPortWindow()
{
    TArray<UUserWidget *> Windows, Widgets;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Windows, UFGInteractWidget::StaticClass(), false);
    const bool bOpen = PortClass && Windows.ContainsByPredicate([](const UUserWidget *Window) {
        const auto *Interact = FindFProperty<FObjectProperty>(Window->GetClass(), TEXT("mInteractObject"));
        const UObject *Target = Interact ? Interact->GetObjectPropertyValue_InContainer(Window) : nullptr;
        return Window->GetCachedWidget().IsValid() && Target && Target->IsA(PortClass);
    });
    if (!bOpen)
        return;
    // ponytail: every widget, every frame, but only while a port's window is open: its rows are made as they are needed.
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, UUserWidget::StaticClass(), false);
    TSet<UObject *> Done;
    for (UUserWidget *Widget : Widgets)
        HideWildcards(Widget, Done);
}

void AHyperdepotSubsystem::OnRestockKey()
{
    if (auto *Remote = CurrentSettings[RestockStacks] > 0.f ? RemoteOf(KeyUser(GetWorld())) : nullptr)
    {
        Remote->NoteUntil = 0.;
        Remote->Server_Restock();
    }
}

void AHyperdepotSubsystem::TickLocalPlayer()
{
    auto *Player = UploadAction && GEngine->GameViewport ? Cast<AFGPlayerController>(GEngine->GetFirstLocalPlayerController(GetWorld())) : nullptr;
    if (!Player)
        return;
    if (Player->bShowMouseCursor)
        TickPortWindow();
    if (Player->InputComponent && BoundInput != Player->InputComponent)
    {
        BoundInput = Player->InputComponent;
        if (auto *Input = Cast<UEnhancedInputComponent>(Player->InputComponent))
        {
            Input->BindAction(UploadAction, ETriggerEvent::Started, this, &AHyperdepotSubsystem::OnUploadKey);
            Input->BindAction(RestockAction, ETriggerEvent::Started, this, &AHyperdepotSubsystem::OnRestockKey);
        }
        else
            UE_LOG(LogHyperdepot, Error, TEXT("Could not bind the upload and restock keys to %s"), *GetNameSafe(Player->InputComponent));
    }
    if (!Panel) // our own: crates and wagons write their prompts in Blueprint, with nowhere to add to
        GEngine->GameViewport->AddViewportWidgetContent(SAssignNew(Panel, SHyperdepotPanel));
    const AFGCharacterPlayer *Character = KeyUser(GetWorld());
    const auto *Remote = RemoteOf(Character);
    AActor *Target = Remote && MayUpload(Character) ? Character->GetBestUsableActor() : nullptr;
    const bool bTarget = Cargo(Target, Character) != nullptr;
    FText Key = UFGInputLibrary::GetInputActionNameAsText(Player, UploadKeyName);
    if (Key.IsEmpty())
        Key = FText::FromString(TEXT("U"));
    if (Remote && FPlatformTime::Seconds() < Remote->NoteUntil)
        Panel->ShowNote(Remote->Note);
    else if (const auto *Depot = AFGCentralStorageSubsystem::Get(GetWorld()); Remote && Remote->UploadingItem && Depot)
        Panel->ShowUpload(Remote->UploadingItem, Remote->Uploaded, GetWorld()->GetTimeSeconds(), Depot->GetCentralStorageTimeToUpload(), Key,
                          bTarget && Target != Remote->Uploading ? NSLOCTEXT("Hyperdepot", "PanelSwitch", "Upload this") : NSLOCTEXT("Hyperdepot", "PanelStop", "Stop"));
    else if (bTarget)
        Panel->ShowKey(Key, NSLOCTEXT("Hyperdepot", "PanelStart", "Upload to depot"));
    else
        Panel->SetVisibility(EVisibility::Collapsed);
}

void UHyperdepotReadings::GetFlowReadingOf(const AFGBuildable *Building, double &Moved, float &Most, float &Content, float &MaxContent, bool &bFluid, bool &bOff, TSubclassOf<UFGItemDescriptor> &Item)
{
    Moved = 0.;
    Most = Content = MaxContent = 0.f;
    bFluid = bOff = false;
    Item = nullptr;
    {
        FScopeLock Locked(&Lock);
        if (const FPassed *Of = Passed.Find(TWeakObjectPtr<const AActor>(Building)))
        {
            Moved = double(Of->Items);
            Item = Of->Last;
        }
    }
    auto *Uploader = Cast<AFGCentralStorageContainer>(const_cast<AFGBuildable *>(Building)); // the game's getter is not const
    if (const UFGInventoryComponent *Holds = Uploader ? Uploader->GetStorageInventory() : nullptr)
        for (int32 Slot = 0; Slot < Holds->GetSizeLinear(); ++Slot)
        {
            FInventoryStack Stack;
            const bool bHas = Holds->GetStackFromIndex(Slot, Stack) && Stack.HasItems();
            const FItem Of = bHas ? FItem(Stack.Item.GetItemClass()) : Item;
            Content += bHas ? Stack.NumItems : 0;
            MaxContent += Of ? UFGItemDescriptor::GetStackSize(Of) : 100; // an empty slot: of what came last
        }
}

void AHyperdepotSubsystem::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    TickLocalPlayer();
    AFGCentralStorageSubsystem *Depot = HasAuthority() && Scratch ? AFGCentralStorageSubsystem::Get(GetWorld()) : nullptr;
    if (!Depot)
        return;
    // What the containers hold, for clients' cost panels (the host counts live).
    PoolTimer -= DeltaSeconds;
    if (PoolTimer <= 0.f)
    {
        PoolTimer = 1.f;
        PoolTotals.Reset();
        if (FromContainersOn())
            for (const auto &[Item, Count] : Pool(this))
                if (Count > 0)
                    PoolTotals.Add(FItemAmount(Item, Count));
    }
    FPoolBypass Bypass;
    for (TActorIterator<AFGPlayerController> It(GetWorld()); It; ++It)
        if (auto *Remote = It->GetRemoteCallObjectOfClass<UHyperdepotRemoteCallObject>())
            Remote->TickUpload(Depot, DeltaSeconds);

    // Port inputs into the depot; what does not fit waits for room.
    // ponytail: an item the depot never takes (it refuses a few) waits in Pending for good. Ports stop taking it after
    // the first game tick, so that is a handful of items.
    TMap<FItem, int32> ToUpload;
    TSet<FItem> Check;
    {
        FScopeLock Locked(&Lock);
        ToUpload = MoveTemp(Pending);
        Pending.Reset();
        Check = Seen;
    }
    for (const auto &[Item, Count] : ToUpload)
        GiveBack(Depot, Item, Count);
    TSet<FItem> NowRefused;
    for (const FItem &Item : Check)
        if (!Depot->CanUploadInventoryItemToCentralStorage(FInventoryItem(Item)))
            NowRefused.Add(Item);

    // Port outputs: top each port's reserve back up from the depot, and return what no output asks for any more.
    TSet<const AActor *> Live;
    TMap<FItem, int32> Back;
    if (PortClass)
        for (TActorIterator<AFGBuildableSplitterSmart> It(GetWorld(), PortClass); It; ++It)
        {
            AFGBuildableSplitterSmart *Port = *It;
            Live.Add(Port);
            bool bNew;
            {
                FScopeLock Locked(&Lock);
                bNew = !Ports.Contains(TWeakObjectPtr<const AActor>(Port));
            }
            if (bNew)
            {
                // Wildcards from an older save. Only once per load: changing the rules redraws an open window.
                TArray<FSplitterSortRule> Rules = Port->GetSortRules();
                if (Rules.RemoveAll([](const FSplitterSortRule &Rule) { return IsWildcard(Rule.ItemClass); }))
                    Port->SetSortRules(Rules);
            }
            TArray<FItem> Sends[Outputs];
            TSet<FItem> Wanted;
            for (const FSplitterSortRule &Rule : Port->GetSortRules())
                if (!IsWildcard(Rule.ItemClass) && Rule.OutputIndex >= 0 && Rule.OutputIndex < Outputs)
                {
                    Sends[Rule.OutputIndex].AddUnique(Rule.ItemClass);
                    Wanted.Add(Rule.ItemClass);
                }
            TMap<FItem, int32> Want;
            {
                FScopeLock Locked(&Lock);
                FPort &State = Ports.FindOrAdd(TWeakObjectPtr<const AActor>(Port));
                for (int32 Output = 0; Output < Outputs; ++Output)
                    State.Sends[Output] = Sends[Output];
                for (auto Held = State.Reserve.CreateIterator(); Held; ++Held)
                    if (!Wanted.Contains(Held->Key))
                    {
                        Back.FindOrAdd(Held->Key) += Held->Value;
                        Held.RemoveCurrent();
                    }
                for (const FItem &Item : Wanted)
                    if (const int32 Has = State.Reserve.FindRef(Item); Has < PortReserve)
                        Want.Add(Item, PortReserve - Has);
            }
            for (const auto &[Item, Count] : Want)
            {
                const int32 Keep = int32(int64(Depot->GetCentralStorageItemLimit(Item)) * int64(CurrentSettings[PortKeepPercent]) / 100);
                if (const int32 Take = FMath::Min(Count, Depot->GetNumItemsFromCentralStorage(Item) - Keep); Take > 0)
                    if (const int32 Got = Depot->TryRemoveItemsFromCentralStorage(Item, Take))
                    {
                        FScopeLock Locked(&Lock);
                        if (FPort *State = Ports.Find(TWeakObjectPtr<const AActor>(Port)))
                            State->Reserve.FindOrAdd(Item) += Got;
                    }
            }
        }
    {
        FScopeLock Locked(&Lock);
        Refused = MoveTemp(NowRefused);
        for (auto It = Passed.CreateIterator(); It; ++It)
            if (!It->Key.IsValid())
                It.RemoveCurrent();
        for (auto It = Ports.CreateIterator(); It; ++It) // dismantled ports give back what they held
            if (!Live.Contains(It->Key.Get()))
            {
                for (const auto &[Item, Count] : It->Value.Reserve)
                    Back.FindOrAdd(Item) += Count;
                It.RemoveCurrent();
            }
    }
    for (const auto &[Item, Count] : Back)
        GiveBack(Depot, Item, Count);

    // Hyper Uploaders: upload everything at once; what the depot has no room for goes to the AWESOME Sink.
    AFGResourceSinkSubsystem *Sink = AFGResourceSinkSubsystem::Get(this);
    if (UploaderClass)
        for (TActorIterator<AFGCentralStorageContainer> It(GetWorld(), UploaderClass); It; ++It)
            if (UFGInventoryComponent *Inventory = It->GetStorageInventory())
                for (int32 Slot = 0; Slot < Inventory->GetSizeLinear(); ++Slot)
                {
                    FInventoryStack Stack;
                    if (!Inventory->GetStackFromIndex(Slot, Stack) || !Stack.HasItems())
                        continue;
                    const FItem Item = Stack.Item.GetItemClass();
                    const int32 Had = Stack.NumItems;
                    ON_SCOPE_EXIT
                    {
                        FInventoryStack Left;
                        if (const int32 Gone = Had - (Inventory->GetStackFromIndex(Slot, Left) ? Left.NumItems : 0); Gone > 0)
                        {
                            FScopeLock Locked(&Lock);
                            CountPassed(*It, Item, Gone);
                        }
                    };
                    for (int32 Try = 0; Try < 64 && Inventory->GetStackFromIndex(Slot, Stack) && Stack.HasItems() &&
                                        Depot->CanUploadInventoryItemToCentralStorage(Stack.Item);
                         ++Try)
                        if (!Depot->UploadItemFromInventoryToCentralStorage(Inventory, Slot))
                            break;
                    // What is left may only be past this tick's 64: it goes up in the next ones.
                    if (!Sink || !Inventory->GetStackFromIndex(Slot, Stack) || !Stack.HasItems() || Depot->CanUploadInventoryItemToCentralStorage(Stack.Item))
                        continue;
                    int32 Sunk = 0;
                    while (Sunk < Stack.NumItems && Sink->AddPoints_ThreadSafe(Stack.Item.GetItemClass()))
                        ++Sunk;
                    if (Sunk > 0)
                        Inventory->RemoveFromIndex(Slot, Sunk);
                }
}
