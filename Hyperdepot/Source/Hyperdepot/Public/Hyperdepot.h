#pragma once
#include "CoreMinimal.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "Settings/FGUserSettingCategory.h"
#include "Subsystem/ModSubsystem.h"
#include "Hyperdepot.generated.h"

/** Heading of the per-save settings (pause menu > Session Settings). */
UCLASS()
class HYPERDEPOT_API UHyperdepotSettingsCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHyperdepotSettingsCategory() { mDisplayName = NSLOCTEXT("Hyperdepot", "SettingsCategory", "Hyperdepot"); }
};

UCLASS()
class HYPERDEPOT_API UHyperdepotGameInstanceModule : public UGameInstanceModule
{
    GENERATED_BODY()
  public:
    UHyperdepotGameInstanceModule() { bRootModule = true; }
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

UCLASS()
class HYPERDEPOT_API UHyperdepotWorldModule : public UGameWorldModule
{
    GENERATED_BODY()
  public:
    UHyperdepotWorldModule();
};

/** Follows this save's settings on the server and sends them to clients (whose depot UI shows the upload time). */
UCLASS()
class HYPERDEPOT_API AHyperdepotSubsystem : public AModSubsystem
{
    GENERATED_BODY()
  public:
    AHyperdepotSubsystem();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    virtual void BeginPlay() override;

  private:
    void OnSetting(FString Id, FVariant Value);
    UFUNCTION()
    void OnRep_Settings();
    FTimerHandle SettingsTimer;
    /** This save's settings, in SettingKey order. */
    UPROPERTY(ReplicatedUsing = OnRep_Settings)
    TArray<float> Settings;
};
