#include "Hyperdepot.h"
#include "Buildables/FGCentralStorageContainer.h"
#include "EngineUtils.h"
#include "FGCentralStorageSubsystem.h"
#include "FGUnlockSubsystem.h"
#include "GameFramework/GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "Modules/ModuleManager.h"
#include "Net/UnrealNetwork.h"
#include "Patching/NativeHookManager.h"
#include "SessionSettings/SessionSetting.h"
#include "SessionSettings/SessionSettingsManager.h"
#include "Settings/FGUserSetting.h"
#include "Settings/FGUserSettingApplyType.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogHyperdepot, Log, All);
IMPLEMENT_MODULE(FDefaultGameModuleImpl, Hyperdepot)

namespace
{
// Session settings (pause menu > Session Settings), kept in each save. A save that never moved a slider stores nothing
// and plays as vanilla.
enum ESetting : int32
{
    SizeMultiplier, // the depot's stacks per item, after research, times this
    UploadPercent,  // upload time, after research, as a percentage of the game's; 0 is instant
    SettingCount
};
constexpr float DefaultSettings[SettingCount] = {1.f, 100.f};
constexpr float SettingMin[SettingCount] = {1.f, 0.f};
constexpr float SettingMax[SettingCount] = {1000.f, 100.f};
const TCHAR *const SettingKeys[SettingCount] = {TEXT("Hyperdepot.SizeMultiplier"), TEXT("Hyperdepot.UploadPercent")};
// The game keeps each item's limit as stacks x stack size in an int32: 1,000,000 stacks of 2,000 still fits.
constexpr int64 MaxStacks = 1000000;
// A zero upload time would leave the depot's upload timer with nothing to count; this is instant to the eye.
constexpr float MinUploadSeconds = 0.01f;
float CurrentSettings[SettingCount] = {1.f, 100.f};

float SettingValue(const FVariant &Value, float Default)
{
    switch (Value.GetType())
    {
    case EVariantTypes::Float: return Value.GetValue<float>();
    case EVariantTypes::Double: return float(Value.GetValue<double>());
    case EVariantTypes::Int32: return float(Value.GetValue<int32>());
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
} // namespace

void UHyperdepotGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    if (Phase == ELifecyclePhase::INITIALIZATION)
        // One slider per setting under pause menu > Session Settings (and on the new game screen); SML stores them in the
        // save. Registered by Super below.
        for (int32 Index = 0; Index < SettingCount; ++Index)
        {
            auto *Setting = NewObject<USMLSessionSetting>(this, *FString::Printf(TEXT("Setting%d"), Index));
            Setting->StrId = SettingKeys[Index];
            Setting->DisplayName = Index == SizeMultiplier ? NSLOCTEXT("Hyperdepot", "SizeName", "Dimensional Depot size multiplier")
                                                           : NSLOCTEXT("Hyperdepot", "UploadName", "Dimensional Depot upload time (%)");
            Setting->ToolTip = Index == SizeMultiplier
                                   ? NSLOCTEXT("Hyperdepot", "SizeTip",
                                               "Multiplies how many stacks of each item the depot holds, research included. 1 is the game's own "
                                               "limit. Lowering it keeps what is stored, but nothing more uploads until it is back under the limit.")
                                   : NSLOCTEXT("Hyperdepot", "UploadTip",
                                               "How long an upload takes, research included, as a percentage of the game's time. 100 is the "
                                               "game's own speed, 0 is instant. Applies to you and to Dimensional Depot Uploaders.");
            Setting->WidgetsToCreate = {FSettingsWidgetLocationDescriptor(UHyperdepotSettingsCategory::StaticClass(),
                                                                          UHyperdepotSettingsCategory::StaticClass(), nullptr, float(Index))};
            Setting->ApplyType = UFGUserSettingApplyType::StaticClass();
            auto *Slider = NewObject<UFGUserSetting_Slider>(Setting);
            Slider->MinValue = Slider->MinDisplayValue = SettingMin[Index];
            Slider->MaxValue = Slider->MaxDisplayValue = SettingMax[Index];
            Slider->MaxFractionalDigits = 0;
            Slider->DefaultSliderValue = DefaultSettings[Index];
            Setting->ValueSelector = Slider;
            SessionSettings.Add(Setting);
        }
    Super::DispatchLifecycleEvent(Phase);
    if (Phase != ELifecyclePhase::INITIALIZATION)
        return;
    // Every time a world's game mode starts (the server's; clients get the host's from AHyperdepotSubsystem): this save's
    // settings, before the depot works out its limits in BeginPlay.
    FGameModeEvents::GameModeInitializedEvent.AddWeakLambda(this, [](AGameModeBase *GameMode) {
        for (int32 Index = 0; Index < SettingCount; ++Index)
            Store(Index, SettingFromOptions(GameMode->OptionsString, Index));
    });
#if !WITH_EDITOR
    // The game asks the unlock subsystem for both, with research applied; we scale its answer.
    SUBSCRIBE_METHOD(AFGUnlockSubsystem::GetCentralStorageItemStackLimit, [](auto &Scope, const AFGUnlockSubsystem *Self) {
        Scope.Override(int32(FMath::Clamp(int64(Scope(Self)) * int64(CurrentSettings[SizeMultiplier]), int64(1), MaxStacks)));
    });
    SUBSCRIBE_METHOD(AFGUnlockSubsystem::GetCentralStorageTimeToUpload, [](auto &Scope, const AFGUnlockSubsystem *Self) {
        Scope.Override(FMath::Max(Scope(Self) * CurrentSettings[UploadPercent] / 100.f, MinUploadSeconds));
    });
#endif
}

UHyperdepotWorldModule::UHyperdepotWorldModule()
{
    bRootModule = true;
    ModSubsystems.Add(AHyperdepotSubsystem::StaticClass());
}

AHyperdepotSubsystem::AHyperdepotSubsystem() { ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer_Replicate; }

void AHyperdepotSubsystem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AHyperdepotSubsystem, Settings);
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
    // The depot may have begun play first; the game mode had the settings in place already, but say what applies.
    Refresh(GetWorld());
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

// Clients: the host's settings.
void AHyperdepotSubsystem::OnRep_Settings()
{
    if (Settings.Num() != SettingCount)
        return;
    for (int32 Index = 0; Index < SettingCount; ++Index)
        Store(Index, Settings[Index]);
    Refresh(GetWorld());
}
