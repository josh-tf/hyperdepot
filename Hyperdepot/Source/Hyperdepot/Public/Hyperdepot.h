#pragma once
#include "CoreMinimal.h"
#include "ItemAmount.h"
#include "FGRecipe.h"
#include "FGRemoteCallObject.h"
#include "FGSaveInterface.h"
#include "FGSchematic.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "Resources/FGBuildingDescriptor.h"
#include "Settings/FGUserSettingCategory.h"
#include "Subsystem/ModSubsystem.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Hyperdepot.generated.h"

/** Heading of the per-save settings (pause menu > Session Settings). */
UCLASS()
class HYPERDEPOT_API UHyperdepotSettingsCategory : public UFGUserSettingCategory
{
    GENERATED_BODY()
  public:
    UHyperdepotSettingsCategory() { mDisplayName = NSLOCTEXT("Hyperdepot", "SettingsCategory", "Hyperdepot"); }
};

/** Build menu entry; one Blueprint child per building (scripts/make-assets.py). Filled in at startup. */
UCLASS(Blueprintable)
class HYPERDEPOT_API UHyperdepotDescriptor : public UFGBuildingDescriptor
{
    GENERATED_BODY()
  public:
    /** Named ours, placed and drawn as the vanilla building it is built on, just after it in the build menu. */
    void Setup(UClass *Buildable, UClass *VanillaDescriptor, const FText &Name, const FText &Description);
};

UCLASS(Blueprintable)
class HYPERDEPOT_API UHyperdepotRecipe : public UFGRecipe
{
    GENERATED_BODY()
  public:
    UHyperdepotRecipe();
    void Setup(TSubclassOf<UFGItemDescriptor> Descriptor, const TArray<FItemAmount> &Cost)
    {
        mProduct = {FItemAmount(Descriptor, 1)};
        mIngredients = Cost;
    }
};

UCLASS()
class HYPERDEPOT_API UHyperdepotUnlock : public UFGUnlockRecipe
{
    GENERATED_BODY()
  public:
    void Add(TSubclassOf<UFGRecipe> Recipe) { mRecipes.AddUnique(Recipe); } // the game's AddRecipe is editor only
};

/** A MAM research; Blueprint children are the nodes of ResearchTree_Hyperdepot (scripts/make-assets.py). */
UCLASS(Blueprintable)
class HYPERDEPOT_API UHyperdepotSchematic : public UFGSchematic
{
    GENERATED_BODY()
  public:
    UHyperdepotSchematic();
    void Setup(const FText &Name, const FText &Description, const TArray<FItemAmount> &Cost, UTexture2D *Icon);
    /** Instead of the recipes it starts with. */
    void SetUnlock(UFGUnlock *Unlock) { mUnlocks = {Unlock}; }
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
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

/** One per player: their upload from a crate, vehicle, container or their own inventory. The client asks; the server keeps
 *  what is being emptied, and AHyperdepotSubsystem::Tick does the uploading. */
UCLASS(NotBlueprintable)
class HYPERDEPOT_API UHyperdepotRemoteCallObject : public UFGRemoteCallObject
{
    GENERATED_BODY()
  public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    /** Start emptying Target (the player's own character for their inventory) into the depot. Stops if that is what is being
     *  emptied already, or if there is no Target. */
    UFUNCTION(Server, Reliable)
    void Server_ToggleUpload(AActor *Target);
    /** Top up the items the player carries from the depot. */
    UFUNCTION(Server, Reliable)
    void Server_Restock();
    /** Shown for a moment where the upload hint goes. */
    UFUNCTION(Client, Reliable)
    void Client_Note(const FText &Text);
    /** Server: uploads as many items as the depot's upload time allows for DeltaSeconds. */
    void TickUpload(class AFGCentralStorageSubsystem *Depot, float DeltaSeconds);
    UPROPERTY(Replicated)
    TObjectPtr<AActor> Uploading;
    /** Client: the last note, shown until then (real time). */
    FText Note;
    double NoteUntil = 0.;

  private:
    float Progress = 0.f; // seconds towards the next item
    bool bUploadedAny = false;
};

/** Follows this save's settings on the server and sends them to clients (whose depot UI shows the upload time). On the
 *  server it also moves items between the depot and the Depot Ports and Hyper Uploaders, on the game thread. */
UCLASS()
class HYPERDEPOT_API AHyperdepotSubsystem : public AModSubsystem, public IFGSaveInterface
{
    GENERATED_BODY()
  public:
    AHyperdepotSubsystem();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual bool ShouldSave_Implementation() const override { return true; }
    /** Puts what the ports hold back into the depot, and what does not fit into Waiting, so a save never loses it. */
    virtual void PreSaveGame_Implementation(int32 SaveVersion, int32 GameVersion) override;
    virtual void PostLoadGame_Implementation(int32 SaveVersion, int32 GameVersion) override;

  private:
    /** The local player's upload and restock keys, and the hint under the crosshair. */
    void TickLocalPlayer();
    void TickPortWindow();
    void OnUploadKey();
    void OnRestockKey();
    UPROPERTY(Transient)
    TObjectPtr<class UInputComponent> BoundInput;
    TSharedPtr<class SWidget> Hint;
    TSharedPtr<class STextBlock> HintText;
    /** Uploads Count of Item through Scratch; returns how many the depot took. */
    int32 AddToDepot(class AFGCentralStorageSubsystem *Depot, TSubclassOf<class UFGItemDescriptor> Item, int32 Count);
    void GiveBack(class AFGCentralStorageSubsystem *Depot, TSubclassOf<class UFGItemDescriptor> Item, int32 Count);
    void ReturnAll(class AFGCentralStorageSubsystem *Depot);
    /** In the save: what ports took in or gave back while the depot was full. */
    UPROPERTY(SaveGame)
    TArray<FItemAmount> Waiting;
    UPROPERTY(Transient)
    TObjectPtr<class UFGInventoryComponent> Scratch;
    void OnSetting(FString Id, FVariant Value);
    UFUNCTION()
    void OnRep_Settings();
    FTimerHandle SettingsTimer;
    /** This save's settings, in SettingKey order. */
    UPROPERTY(ReplicatedUsing = OnRep_Settings)
    TArray<float> Settings;
    UFUNCTION()
    void OnRep_PoolTotals();
    /** What every storage container holds, for clients' cost panels; refreshed each second. */
    UPROPERTY(ReplicatedUsing = OnRep_PoolTotals)
    TArray<FItemAmount> PoolTotals;
    float PoolTimer = 0.f;
};
