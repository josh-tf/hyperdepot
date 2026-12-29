#pragma once
#include "CoreMinimal.h"
#include "Configuration/ModConfiguration.h"
#include "FGBuildCategory.h"
#include "FGBuildSubCategory.h"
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

/** Heading of the per-save settings (pause menu > Mod Savegame Settings). */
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
    /** Into the shared Hyper tab, or back to the inline place Setup copied from the vanilla building. */
    void PlaceInMenu(bool InHyperTab);

  private:
    // Properties, so the game's categories stay loaded while only these point at them.
    UPROPERTY(Transient)
    TSubclassOf<UFGCategory> InlineCategory;
    UPROPERTY(Transient)
    TArray<TSubclassOf<UFGCategory>> InlineSubCategories;
};

/** The shared "Hyper" build menu tab (pause menu > Mods > Hyperdepot). Hyperbelt, Hyperpipes and Hyperspawner define the same
 *  tab; all four use the first one loaded, ours last (see HyperTab in Hyperdepot.cpp), so one tab holds whichever are installed. */
UCLASS()
class HYPERDEPOT_API UHyperdepotHyperCategory : public UFGBuildCategory
{
    GENERATED_BODY()
  public:
    UHyperdepotHyperCategory();
};

/** Client-side preferences (pause menu > Mods): where the build menu shows Hyperdepot's buildings. */
UCLASS()
class HYPERDEPOT_API UHyperdepotConfig : public UModConfiguration
{
    GENERATED_BODY()
  public:
    UHyperdepotConfig();
};

/** Hyperdepot's section in the Hyper tab. Inline, the buildings sit in the game's own sections. */
UCLASS()
class HYPERDEPOT_API UHyperdepotSubCategory : public UFGBuildSubCategory
{
    GENERATED_BODY()
  public:
    UHyperdepotSubCategory()
    {
        mDisplayName = NSLOCTEXT("Hyperdepot", "Section", "Hyperdepot");
        mMenuPriority = 12.f; // after Hyperstorage's containers and tanks (10, 11), before Hypermachines' machines (20 on)
    }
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
    UHyperdepotGameInstanceModule();
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

  private:
    /** Applies the "Show in the Hyper tab" setting; bound to its change so the build menu follows at once. */
    UFUNCTION()
    void PlaceInMenu();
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
    /** Start emptying Target into the depot, or stop if that is what is being emptied already. The player's own character stands
     *  for nothing in particular: it stops whatever is being emptied, or starts on their inventory if nothing is. */
    UFUNCTION(Server, Reliable)
    void Server_ToggleUpload(AActor *Target);
    /** Top up the items the player carries from the depot. */
    UFUNCTION(Server, Reliable)
    void Server_Restock();
    /** Shown on the panel for a moment. */
    UFUNCTION(Client, Reliable)
    void Client_Note(const FText &Text);
    /** Server: uploads as many items as the depot's upload time allows for DeltaSeconds. */
    void TickUpload(class AFGCentralStorageSubsystem *Depot, float DeltaSeconds);
    UPROPERTY(Replicated)
    TObjectPtr<AActor> Uploading;
    /** For the panel: the item going up now, none when nothing is (a client may not know Uploading once it is far away), and
     *  how many have gone. Properties, so however fast it goes the client gets the latest and no message per item. */
    UPROPERTY(Replicated)
    TSubclassOf<UFGItemDescriptor> UploadingItem;
    UPROPERTY(Replicated)
    int32 Uploaded = 0;
    /** The last note; the client shows it until then (real time). */
    FText Note;
    double NoteUntil = 0.;

  private:
    float Progress = 0.f; // seconds towards the next item
    void Say(const FText &Text);
    /** Ends the upload and says how many went up, or why none did. */
    void Finish(const FText &IfNone);
};

/** For Hypermonitors, which finds it by these names and this shape (its docs/design.md, "Other mods"): what passed through a Depot Port, in
 *  and out, or a Hyper Uploader, and what the uploader holds. A static function, as both buildings are Blueprints of the game's own classes. */
UCLASS()
class HYPERDEPOT_API UHyperdepotReadings : public UObject
{
    GENERATED_BODY()
  public:
    UFUNCTION()
    static void GetFlowReadingOf(const AFGBuildable *Building, double &Moved, float &Most, float &Content, float &MaxContent, bool &bFluid, bool &bOff, TSubclassOf<UFGItemDescriptor> &Item);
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
    friend struct FHyperdepotSelfTest; // Private/SelfTest.inl, in test builds only
    /** The local player's upload and restock keys, and the panel under the crosshair. */
    void TickLocalPlayer();
    void TickPortWindow();
    void OnUploadKey();
    void OnRestockKey();
    UPROPERTY(Transient)
    TObjectPtr<class UInputComponent> BoundInput;
    TSharedPtr<class SHyperdepotPanel> Panel;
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
