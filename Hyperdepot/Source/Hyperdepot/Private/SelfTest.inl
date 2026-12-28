// In-game checks of the real code paths, on a dedicated server with nobody on it. Test builds only: scripts/self-test.sh.
// It ends in the middle of an upload with the depot full. Save and load then, and the next run checks nothing was lost. To
// start over in a new game instead, delete Saved/HyperdepotSelfTest.txt first, or it fails for what that game does not hold.
#include "Equipment/FGEquipment.h"
#include "FGBuildableSubsystem.h"
#include "FGCharacterPlayer.h"
#include "FGConstructDisqualifier.h"
#include "FGDismantleInterface.h"
#include "FGItemPickup_Spawnable.h"
#include "FGRecipeManager.h"
#include "FGSchematicManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

struct FHyperdepotSelfTest
{
    AHyperdepotSubsystem *Mod;
    UWorld *World = Mod->GetWorld();
    AFGCentralStorageSubsystem *Depot = AFGCentralStorageSubsystem::Get(World);
    AFGUnlockSubsystem *Unlocks = AFGUnlockSubsystem::Get(World);
    UClass *Plate = Part(TEXT("IronPlate")), *Rod = Part(TEXT("IronRod"));
    UClass *Saw = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Equipment/Chainsaw/Desc_Chainsaw.Desc_Chainsaw_C"));
    UClass *Inhaler = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Equipment/Medkit/Desc_Medkit.Desc_Medkit_C"));
    UClass *StorageClass = Vanilla(TEXT("StorageContainerMk1/Build_StorageContainerMk1.Build_StorageContainerMk1_C"));
    AFGPlayerController *Controller = nullptr;
    AFGCharacterPlayer *Player = nullptr;
    UHyperdepotRemoteCallObject *Remote = nullptr;
    UFGInventoryComponent *Bag = nullptr, *Box = nullptr;
    AFGBuildableStorage *BoxActor = nullptr;
    int32 Passes = 0, Failures = 0;

    static UClass *Part(const TCHAR *Name)
    {
        return LoadClass<UFGItemDescriptor>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/Resource/Parts/%s/Desc_%s.Desc_%s_C"), Name, Name, Name));
    }
    void Check(bool bPass, const FString &What)
    {
        ++(bPass ? Passes : Failures);
        UE_LOG(LogHyperdepot, Display, TEXT("SELFTEST %s %s"), bPass ? TEXT("pass") : TEXT("FAIL"), *What);
    }
    // What SML calls when a slider moves, without its wait.
    void Set(ESetting Index, float Value)
    {
        Mod->OnSetting(SettingKeys[Index], FVariant(Value));
        Refresh(World);
    }
    int32 Own(FItem Item) const
    {
        FPoolBypass Bypass;
        return Depot->GetNumItemsFromCentralStorage(Item);
    }
    // Makes the depot hold Count.
    void Put(FItem Item, int32 Count)
    {
        FPoolBypass Bypass;
        if (const int32 Has = Own(Item); Has > Count)
            Depot->TryRemoveItemsFromCentralStorage(Item, Has - Count);
        else
            Mod->AddToDepot(Depot, Item, Count - Has);
        if (Own(Item) != Count)
            Check(false, FString::Printf(TEXT("the depot should hold %d %s for this, not %d"), Count, *GetNameSafe(Item), Own(Item)));
    }
    // Every one of Item in the world: depot, ports, containers and the player.
    int32 Everywhere(FItem Item) const
    {
        int32 Total = Own(Item) + (Bag ? Bag->GetNumItems(Item) : 0);
        for (TActorIterator<AFGBuildableStorage> It(World); It; ++It)
            if (InPool(*It))
                Total += It->GetStorageInventory()->GetNumItems(Item);
        FScopeLock Locked(&Lock);
        Total += Pending.FindRef(Item);
        for (const auto &[Port, State] : Ports)
            Total += State.Reserve.FindRef(Item);
        return Total;
    }
    template <class T> T *Build(UClass *Class, float X)
    {
        const FTransform At(FVector(X, 0., 50000.));
        auto *Building = Cast<T>(AFGBuildableSubsystem::Get(World)->BeginSpawnBuildable(Class, At));
        Building->FinishSpawning(At);
        return Building;
    }
    void Upload()
    {
        for (int32 Tick = 0; Tick < 5000 && Remote->Uploading; ++Tick)
            Mod->Tick(0.05f);
    }
    static FString Uploaded(int32 Count) { return FText::Format(INVTEXT("Uploaded {0} {1}"), Count, Count == 1 ? INVTEXT("item") : INVTEXT("items")).ToString(); }
    // What the player's panel has to go on once an upload is over.
    void Says(const TCHAR *When, int32 Count, const FString &Note, const UHyperdepotRemoteCallObject *Whose = nullptr)
    {
        Whose = Whose ? Whose : Remote;
        Check(!Whose->Uploading && !Whose->UploadingItem && Whose->Uploaded == Count && Whose->Note.ToString() == Note,
              FString::Printf(TEXT("%s: counted %d, \"%s\""), When, Whose->Uploaded, *Whose->Note.ToString()));
    }
    AFGCharacterPlayer *Join(AFGPlayerController *&OutController, float X)
    {
        FActorSpawnParameters Always;
        Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        UClass *PlayerClass = LoadClass<AFGCharacterPlayer>(nullptr, TEXT("/Game/FactoryGame/Character/Player/Char_Player.Char_Player_C"));
        auto *Character = World->SpawnActor<AFGCharacterPlayer>(PlayerClass, FTransform(FVector(X, 0., 50000.)), Always);
        OutController = World->SpawnActor<AFGPlayerController>(World->GetAuthGameMode()->PlayerControllerClass, Always);
        if (Character && OutController)
            OutController->Possess(Character);
        return Character;
    }
    static UHyperdepotRemoteCallObject *Ours(AFGPlayerController *Of)
    {
        auto *Found = Of->GetRemoteCallObjectOfClass<UHyperdepotRemoteCallObject>();
        return Found ? Found : Cast<UHyperdepotRemoteCallObject>(Of->RegisterRemoteCallObjectClass(UHyperdepotRemoteCallObject::StaticClass()));
    }
    bool HasResearch(const TCHAR *Asset) const
    {
        UClass *Research = Load(Asset);
        return Research && AFGSchematicManager::Get(World)->IsSchematicPurchased(Research);
    }
    static FString StateFile() { return FPaths::ProjectSavedDir() / TEXT("HyperdepotSelfTest.txt"); }
    FString State() const
    {
        return FString::Printf(TEXT("%d plates, %d rods, %d stacks, %.4f s"), Everywhere(Plate), Everywhere(Rod), Depot->GetCentralStorageItemStackLimit(), Depot->GetCentralStorageTimeToUpload());
    }

    void Settings()
    {
        Set(SizeMultiplier, 1.f);
        const int32 Stacks = Depot->GetCentralStorageItemStackLimit();
        Set(SizeMultiplier, 10.f);
        const int32 Ten = Depot->GetCentralStorageItemStackLimit();
        Set(SizeMultiplier, 5000.f);
        Check(Stacks > 0 && Ten == Stacks * 10 && Depot->GetCentralStorageItemStackLimit() == Stacks * 1000,
              FString::Printf(TEXT("size multiplier: %d stacks, at 10 %d, past the slider's end %d"), Stacks, Ten, Depot->GetCentralStorageItemStackLimit()));
        Set(SizeMultiplier, 1.f);
        const float Seconds = Depot->GetCentralStorageTimeToUpload();
        Set(UploadPercent, 50.f);
        const float Half = Depot->GetCentralStorageTimeToUpload();
        Set(UploadPercent, 0.f);
        Check(FMath::IsNearlyEqual(Half * 2.f, Seconds, 0.001f) && Depot->GetCentralStorageTimeToUpload() == MinUploadSeconds,
              FString::Printf(TEXT("upload time %.3f s, at 50%% %.3f s, at 0%% %.3f s"), Seconds, Half, Depot->GetCentralStorageTimeToUpload()));

        Put(Plate, 100);
        Box->Empty();
        Box->AddStack(FInventoryStack(150, Plate), true);
        auto *Second = Build<AFGBuildableStorage>(StorageClass, 1600.f);
        Second->GetStorageInventory()->AddStack(FInventoryStack(40, Plate), true);
        Set(FromContainers, 0.f);
        const int32 Off = Depot->GetNumItemsFromCentralStorage(Plate), Before = Everywhere(Plate);
        Set(FromContainers, 1.f);
        ServerPoolFrame = MAX_uint64; // the containers are counted once a frame, and this is all one frame
        const int32 On = Depot->GetNumItemsFromCentralStorage(Plate);
        const bool bAll = CanCover(Mod, nullptr, {FItemAmount(Plate, 290)}), bMore = CanCover(Mod, nullptr, {FItemAmount(Plate, 291)});
        Check(bAll && !bMore, FString::Printf(TEXT("100 in the depot, 150 and 40 in two containers: 290 is %s, 291 is %s"), bAll ? TEXT("affordable") : TEXT("not"), bMore ? TEXT("affordable") : TEXT("not")));
        const int32 Spent = Depot->TryRemoveItemsFromCentralStorage(Plate, 130), Left = Box->GetNumItems(Plate) + Second->GetStorageInventory()->GetNumItems(Plate);
        Check(Off == 100 && On == 290 && Spent == 130 && Own(Plate) == 0 && Left == 160 && Everywhere(Plate) + Spent == Before,
              FString::Printf(TEXT("spending from containers: off counts %d, on %d; spent %d, depot first, %d left in the two containers"), Off, On, Spent, Left));
        Second->Destroy();
    }

    // Belts empty a full depot through a port, down to what it leaves.
    void PortFloor(float Keep, bool bContainers)
    {
        Set(PortKeepPercent, Keep);
        Set(FromContainers, bContainers);
        const int32 Limit = Depot->GetCentralStorageItemLimit(Plate), Floor = Limit * int32(Keep) / 100;
        Put(Plate, Limit);
        Box->Empty();
        Box->AddStack(FInventoryStack(400, Plate), true);
        const int32 Before = Everywhere(Plate);
        auto *Port = Build<AFGBuildableSplitterSmart>(PortClass, 3000.f);
        FSplitterSortRule Rules[2];
        Rules[0].ItemClass = Plate;
        Rules[0].OutputIndex = 0;
        Rules[1].ItemClass = UFGWildCardDescriptor::StaticClass();
        Rules[1].OutputIndex = 1;
        Port->SetSortRules(TArray<FSplitterSortRule>(Rules, 2));
        int32 Sent = 0;
        for (int32 Idle = 0; Idle < 3;)
        {
            Mod->Tick(0.01f);
            const int32 Was = Sent;
            while (FHyperdepotHooks::Grab(Port, 0) == Plate)
                ++Sent;
            Idle = Sent == Was ? Idle + 1 : 0;
        }
        Check(Own(Plate) == Floor && Sent == Limit - Floor && Box->GetNumItems(Plate) == 400 && Everywhere(Plate) + Sent == Before,
              FString::Printf(TEXT("port leaving %.0f%% of %d, containers %s: sent %d, left %d, %d still in the container"), Keep, Limit, bContainers ? TEXT("on") : TEXT("off"), Sent,
                              Own(Plate), Box->GetNumItems(Plate)));
        Check(Port->GetSortRules().Num() == 1, TEXT("the port dropped its wildcard rule"));
        if (Floor > 0)
        {
            Set(FromContainers, 0.f);
            Check(Depot->TryRemoveItemsFromCentralStorage(Plate, 5) == 5, TEXT("a player still spends what ports leave"));
        }
        Port->Destroy();
        Mod->Tick(0.01f);
    }

    // What a port holds goes back when the world is saved or it is dismantled, with the depot full both times.
    void PortGivesBack()
    {
        Set(PortKeepPercent, DefaultSettings[PortKeepPercent]);
        const int32 Limit = Depot->GetCentralStorageItemLimit(Plate);
        Put(Plate, Limit);
        auto *Port = Build<AFGBuildableSplitterSmart>(PortClass, 3000.f);
        FSplitterSortRule Rule;
        Rule.ItemClass = Plate;
        Rule.OutputIndex = 0;
        Port->SetSortRules({Rule});
        Mod->Tick(0.01f);
        Put(Plate, Limit); // full again, with the port's reserve on top
        const int32 Before = Everywhere(Plate);
        IFGSaveInterface::Execute_PreSaveGame(Mod, 0, 0);
        const int32 Saved = Own(Plate) + Box->GetNumItems(Plate) + (Mod->Waiting.Num() == 1 ? Mod->Waiting[0].Amount : 0);
        Check(Before == Limit + PortReserve + Box->GetNumItems(Plate) && Saved == Before && Everywhere(Plate) == Before,
              FString::Printf(TEXT("saving with a full depot: %d plates, %d in the save"), Before, Saved));
        {
            FScopeLock Locked(&Lock);
            Pending.Reset(); // as a fresh load finds it
        }
        IFGSaveInterface::Execute_PostLoadGame(Mod, 0, 0);
        Check(Everywhere(Plate) == Before, FString::Printf(TEXT("loading it: %d plates"), Everywhere(Plate)));
        Mod->Tick(0.01f);
        Put(Rod, Depot->GetCentralStorageItemLimit(Rod));
        FSplitterSortRule Rods = Rule;
        Rods.ItemClass = Rod;
        Port->SetSortRules({Rods});
        const int32 RodsBefore = Everywhere(Rod);
        Mod->Tick(0.01f);
        Check(FHyperdepotHooks::Grab(Port, 0) == Rod && Everywhere(Plate) == Before && Everywhere(Rod) == RodsBefore - 1,
              FString::Printf(TEXT("the port set to rods instead: %d plates, and it sends rods"), Everywhere(Plate)));
        Port->SetSortRules({Rule});
        Put(Rod, 0);
        Mod->Tick(0.01f);
        Port->Destroy();
        Mod->Tick(0.01f);
        Check(Everywhere(Plate) == Before, FString::Printf(TEXT("dismantling the port: %d plates"), Everywhere(Plate)));
        Put(Plate, 0);
        Mod->Tick(0.01f);
        Check(Own(Plate) == Before - Limit - Box->GetNumItems(Plate) && Pending.IsEmpty(), FString::Printf(TEXT("what waited went in once there was room: %d"), Own(Plate)));
    }

    void ContainerUpload()
    {
        Put(Plate, 0);
        const int32 Limit = Depot->GetCentralStorageItemLimit(Plate);
        Box->Empty();
        Box->AddStack(FInventoryStack(Limit + 50, Plate), true);
        const int32 Before = Everywhere(Plate);
        Set(UploadPercent, 100.f);
        Remote->Server_ToggleUpload_Implementation(BoxActor);
        Check(Remote->Uploading == BoxActor, TEXT("a container starts uploading"));
        Mod->Tick(Depot->GetCentralStorageTimeToUpload() * 3.5f);
        Check(Own(Plate) == 3 && Everywhere(Plate) == Before && Remote->Uploaded == 3 && Remote->UploadingItem == Plate,
              FString::Printf(TEXT("three and a half upload times: %d uploaded, counted %d, now %s"), Own(Plate), Remote->Uploaded, *GetNameSafe(Remote->UploadingItem)));
        Remote->Server_ToggleUpload_Implementation(BoxActor);
        Says(TEXT("stopped"), 3, Uploaded(3));
        Mod->Tick(100.f);
        Check(!Remote->Uploading && Own(Plate) == 3, TEXT("the key again stops it"));
        Remote->Server_ToggleUpload_Implementation(BoxActor);
        Remote->Server_ToggleUpload_Implementation(Player); // what the key asks for when not looking at it
        Check(!Remote->Uploading, TEXT("the key stops it from anywhere, and does not start on the inventory"));
        Says(TEXT("stopped at once"), 0, TEXT("Stopped, nothing uploaded"));
        Set(UploadPercent, 0.f);
        Set(FromContainers, 1.f);
        ServerPoolFrame = MAX_uint64;
        const int32 Counted = Depot->GetNumItemsFromCentralStorage(Plate);
        Remote->Server_ToggleUpload_Implementation(BoxActor);
        Upload();
        Check(Counted == Limit + 50 && Depot->GetNumItemsFromCentralStorage(Plate) == Counted,
              FString::Printf(TEXT("counted to spend in the same frame: %d before the upload, %d after"), Counted, Depot->GetNumItemsFromCentralStorage(Plate)));
        Check(Own(Plate) == Limit && Box->GetNumItems(Plate) == 50 && !Remote->Uploading && Everywhere(Plate) == Before,
              FString::Printf(TEXT("container into a depot with room for %d: %d in it, %d left"), Limit, Own(Plate), Box->GetNumItems(Plate)));
        Says(TEXT("container"), Limit - 3, Uploaded(Limit - 3));
        Remote->Server_ToggleUpload_Implementation(BoxActor);
        Upload();
        Says(TEXT("container into a full depot"), 0, TEXT("Nothing to upload: depot full, or only equipment"));

        // What would lose something in the depot stays: equipment, and an item with a state of its own, as a half-empty magazine has.
        FInventoryItem Used(Plate);
        Used.SetItemState(FFGDynamicStruct(FItemAmount(Rod, 1)));
        const int32 Saws = Own(Saw);
        Box->Empty();
        Put(Plate, 0);
        Box->AddStack(FInventoryStack(1, Saw), true);
        Box->AddStack(FInventoryStack(Used), true);
        Box->AddStack(FInventoryStack(20, Plate), true);
        Remote->Server_ToggleUpload_Implementation(BoxActor);
        Upload();
        Says(TEXT("container with equipment"), 20, Uploaded(20));
        Check(Box->GetNumItems(Saw) == 1 && Own(Saw) == Saws && Box->GetNumItems(Plate) == 1 && Own(Plate) == 20,
              FString::Printf(TEXT("the chainsaw and the used item stay in a container: %d and %d"), Box->GetNumItems(Saw), Box->GetNumItems(Plate)));
        Remote->Server_ToggleUpload_Implementation(BoxActor);
        Upload();
        Says(TEXT("container of only equipment"), 0, TEXT("Nothing to upload: depot full, or only equipment"));
        Box->Empty();
        AFGCrate *Crate = AFGItemPickup_Spawnable::SpawnInventoryCrate(World, {FInventoryStack(1, Saw), FInventoryStack(20, Plate)}, Player->GetActorLocation());
        Remote->Server_ToggleUpload_Implementation(Crate);
        Upload();
        Says(TEXT("crate with equipment"), 20, Uploaded(20));
        Check(IsValid(Crate) && Crate->GetInventory()->GetNumItems(Saw) == 1 && Own(Saw) == Saws, TEXT("the chainsaw stays in the crate, and the crate stays"));
        if (IsValid(Crate))
            Crate->Destroy();

        auto *Far = Build<AFGBuildableStorage>(StorageClass, 10000.f);
        Remote->Server_ToggleUpload_Implementation(Far);
        Check(!Remote->Uploading, TEXT("the server refuses a container out of reach"));
        Far->Destroy();
        auto *Uploader = Build<AFGCentralStorageContainer>(UploaderClass, -800.f);
        Remote->Server_ToggleUpload_Implementation(Uploader);
        Check(!Remote->Uploading, TEXT("and a depot uploader"));
        Uploader->Destroy();
    }

    // A Hyper Uploader with a stack of 200, more than it uploads in a tick, and Room left in the depot.
    void UploaderSinks(int32 Room)
    {
        const int32 Limit = Depot->GetCentralStorageItemLimit(Plate), Sunk = FMath::Max(0, 200 - Room);
        Put(Plate, Limit - Room);
        auto *Sink = AFGResourceSinkSubsystem::Get(World);
        const auto Points = [&] {
            Sink->Tick(0.f); // adds up what was queued
            return Sink->GetNumTotalPoints(EResourceSinkTrack::RST_Default);
        };
        const int64 Before = Points();
        Sink->AddPoints_ThreadSafe(Plate);
        const int64 Each = Points() - Before;
        auto *Uploader = Build<AFGCentralStorageContainer>(UploaderClass, -800.f);
        UFGInventoryComponent *Inventory = Uploader->GetStorageInventory();
        const int32 Added = Inventory->AddStack(FInventoryStack(200, Plate), true);
        for (int32 Tick = 0; Tick < 10; ++Tick)
            Mod->Tick(0.01f);
        const int64 Earned = Points() - Before - Each;
        Check(Added == 200 && Each > 0 && Own(Plate) == Limit - Room + 200 - Sunk && Inventory->IsEmpty() && Earned == Sunk * Each,
              FString::Printf(TEXT("Hyper Uploader, 200 plates with room for %d: %d went up, %lld points at %lld each"), Room, Own(Plate) - Limit + Room, Earned, Each));
        Uploader->Destroy();
    }

    void InventoryUpload()
    {
        Set(SizeMultiplier, 10.f);
        Set(UploadPercent, 0.f);
        Set(FromContainers, 1.f);
        Put(Rod, 0);
        Box->Empty();
        Box->AddStack(FInventoryStack(100, Rod), true); // in a container, which is not the depot holding some
        const bool bSaws = Saw && Mod->AddToDepot(Depot, Saw, 1) == 1;
        FInventoryItem Used(Plate); // a plate with a state of its own, as a half-empty magazine has
        Used.SetItemState(FFGDynamicStruct(FItemAmount(Rod, 1)));
        for (const int32 Keep : {1, 2, 0})
        {
            Set(KeepStacks, Keep);
            Put(Plate, 10);
            Bag->Empty();
            Bag->AddStack(FInventoryStack(450, Plate), true);
            Bag->AddStack(FInventoryStack(100, Rod), true);
            Bag->AddStack(FInventoryStack(1, Saw), true);
            if (Keep == 0)
                Bag->AddStack(FInventoryStack(Used), true);
            const int32 Before = Everywhere(Plate), Left = Keep > 0 ? Keep * 200 : 1;
            Remote->Server_ToggleUpload_Implementation(Player);
            Upload();
            Check(Bag->GetNumItems(Plate) == Left && Own(Plate) == Before - Left && Everywhere(Plate) == Before,
                  FString::Printf(TEXT("inventory upload keeping %d stacks: %d plates kept, %d in the depot"), Keep, Bag->GetNumItems(Plate), Own(Plate)));
            Says(TEXT("inventory"), Before - Left - 10, Uploaded(Before - Left - 10));
            Check(Bag->GetNumItems(Rod) == 100 && Own(Rod) == 0 && Bag->GetNumItems(Saw) == 1,
                  FString::Printf(TEXT("rods the depot has none of stay, and the chainsaw (%s the depot)"), bSaws ? TEXT("one is in") : TEXT("not allowed in")));
        }
        Remote->Server_ToggleUpload_Implementation(Player);
        Upload();
        Says(TEXT("inventory with nothing spare"), 0, TEXT("Nothing spare the depot holds and has room for"));
        Bag->Empty();
        Bag->AddStack(FInventoryStack(1, Plate), true);
        Remote->Server_ToggleUpload_Implementation(Player);
        Upload();
        Says(TEXT("inventory of one"), 1, TEXT("Uploaded 1 item"));
        Bag->AddStack(FInventoryStack(100, Plate), true);
        const int32 Before = Everywhere(Plate);
        Set(UploadPercent, 100.f);
        Remote->Server_ToggleUpload_Implementation(Player);
        Mod->Tick(Depot->GetCentralStorageTimeToUpload() * 2.5f);
        Controller->UnPossess(); // what dying or leaving does to it
        Mod->Tick(100.f);
        Check(!Remote->Uploading && Bag->GetNumItems(Plate) == 98 && Everywhere(Plate) == Before, FString::Printf(TEXT("losing the player stops it: %d of 100 left on them"), Bag->GetNumItems(Plate)));
        Controller->Possess(Player);
        Remote->Server_ToggleUpload_Implementation(Player);
        Set(UploadInventory, 0.f);
        Mod->Tick(100.f);
        const bool bStopped = !Remote->Uploading;
        Remote->Server_ToggleUpload_Implementation(Player);
        Check(bStopped && !Remote->Uploading && Bag->GetNumItems(Plate) == 98, TEXT("turned off, it stops and does not start"));
        Set(UploadInventory, 1.f);
        Set(KeepStacks, DefaultSettings[KeepStacks]);
    }

    // A crate, a second player, and targets that go away in the middle of an upload.
    void Interruptions()
    {
        Set(SizeMultiplier, 20.f);
        Set(UploadPercent, 0.f);
        Box->Empty();
        Bag->Empty();
        Put(Plate, 0);
        AFGCrate *Crate = AFGItemPickup_Spawnable::SpawnInventoryCrate(World, {FInventoryStack(200, Plate), FInventoryStack(50, Plate)}, Player->GetActorLocation());
        Remote->Server_ToggleUpload_Implementation(Crate);
        Upload();
        // The game removes the crate itself, a little later.
        Check(Own(Plate) == 250 && !Remote->Uploading && (!IsValid(Crate) || Crate->GetInventory()->IsEmpty()), FString::Printf(TEXT("a crate of 250: %d uploaded"), Own(Plate)));

        auto *Doomed = Build<AFGBuildableStorage>(StorageClass, 400.f);
        Doomed->GetStorageInventory()->AddStack(FInventoryStack(500, Plate), true);
        Remote->Server_ToggleUpload_Implementation(Doomed);
        Mod->Tick(0.05f);
        IFGDismantleInterface::Execute_Dismantle(Doomed);
        Mod->Tick(0.05f);
        Mod->Tick(0.05f);
        Check(!Remote->Uploading && Own(Plate) == 250 + MaxUploadsPerTick, FString::Printf(TEXT("dismantling a container stops its upload: %d in the depot"), Own(Plate)));
        Says(TEXT("dismantled"), MaxUploadsPerTick, Uploaded(MaxUploadsPerTick));
        Box->AddStack(FInventoryStack(100, Plate), true);
        Remote->Server_ToggleUpload_Implementation(BoxActor);
        Mod->Tick(0.05f);
        Remote->Uploading = nullptr; // as garbage collection leaves it
        Mod->Tick(0.05f);
        Says(TEXT("collected"), MaxUploadsPerTick, Uploaded(MaxUploadsPerTick));
        Box->Empty();

        AFGPlayerController *Second = nullptr;
        AFGCharacterPlayer *Other = Join(Second, -300.f);
        if (!Other || !Second)
            return Check(false, TEXT("no second player"));
        UHyperdepotRemoteCallObject *Theirs = Ours(Second);
        Other->GetInventory()->Empty();
        Other->GetInventory()->AddStack(FInventoryStack(1000, Plate), true);
        Remote->Server_ToggleUpload_Implementation(Other);
        Check(!Remote->Uploading, TEXT("the server refuses another player's inventory"));

        Box->AddStack(FInventoryStack(1000, Plate), true);
        const int32 Before = Everywhere(Plate);
        Remote->Server_ToggleUpload_Implementation(BoxActor);
        Theirs->Server_ToggleUpload_Implementation(BoxActor);
        Mod->Tick(0.05f);
        const int32 Two = 1000 - Box->GetNumItems(Plate);
        Upload();
        Mod->Tick(0.05f);
        Check(Two == 2 * MaxUploadsPerTick && Box->IsEmpty() && Everywhere(Plate) == Before && !Remote->Uploading && !Theirs->Uploading,
              FString::Printf(TEXT("two players emptying one container: %d in the first tick, then all of it"), Two));
        Check(Remote->Uploaded + Theirs->Uploaded == 1000, FString::Printf(TEXT("each counts their own: %d and %d"), Remote->Uploaded, Theirs->Uploaded));

        Theirs->Server_ToggleUpload_Implementation(Other);
        Mod->Tick(0.05f);
        const int32 Gone = Own(Plate) - Before;
        UGameplayStatics::ApplyDamage(Other, 1.e6f, nullptr, nullptr, UDamageType::StaticClass());
        Mod->Tick(0.05f);
        Mod->Tick(0.05f);
        int32 Left = Other->GetInventory()->GetNumItems(Plate);
        for (TActorIterator<AFGCrate> It(World); It; ++It)
            Left += It->GetInventory()->GetNumItems(Plate);
        Check(!Other->IsAliveAndWell() && !Theirs->Uploading && Gone == MaxUploadsPerTick && Own(Plate) - Before + Left == 1000,
              FString::Printf(TEXT("dying stops the upload (%s): %d uploaded, %d left"), Other->IsAliveAndWell() ? TEXT("alive") : TEXT("dead"), Own(Plate) - Before, Left));
        Second->Destroy();
        Other->Destroy();
    }

    // Presses the restock key with Carried plates on the player and Stored in the depot.
    void RestockOnce(int32 Stacks, int32 Carried, int32 Stored, int32 Wanted)
    {
        Set(RestockStacks, Stacks);
        Bag->Remove(Plate, Bag->GetNumItems(Plate));
        Bag->AddStack(FInventoryStack(Carried, Plate), true);
        Put(Plate, Stored);
        const int32 Before = Everywhere(Plate);
        Remote->Server_Restock_Implementation();
        const FString Note = Wanted == Carried ? TEXT("Nothing to restock: topped up, full or none left") : Uploaded(Wanted - Carried).Replace(TEXT("Uploaded"), TEXT("Restocked"));
        Check(Stacks == 0 || Remote->Note.ToString() == Note, TEXT("restock says ") + Remote->Note.ToString());
        Check(Bag->GetNumItems(Plate) == Wanted && Own(Plate) == Stored - (Wanted - Carried) && Everywhere(Plate) == Before,
              FString::Printf(TEXT("restock to %d stacks, carrying %d with %d in the depot: now %d and %d"), Stacks, Carried, Stored, Bag->GetNumItems(Plate), Own(Plate)));
    }
    void Restock()
    {
        Set(FromContainers, 1.f);
        Box->Empty();
        Box->AddStack(FInventoryStack(400, Plate), true); // never touched: from the depot only
        Put(Rod, 50);
        Bag->Empty();
        Bag->AddStack(FInventoryStack(1, Saw), true);
        RestockOnce(1, 30, 1000, 200);
        RestockOnce(3, 30, 1000, 600);
        RestockOnce(1, 450, 1000, 600);
        RestockOnce(1, 200, 1000, 200);
        RestockOnce(1, 30, 20, 50);
        RestockOnce(0, 30, 1000, 30);
        Remote->Server_ToggleUpload_Implementation(Player);
        Check(Remote->Uploading == Player, TEXT("uploading the inventory"));
        RestockOnce(1, 30, 1000, 200);
        Check(!Remote->Uploading, TEXT("restocking stops that"));
        Check(Bag->GetNumItems(Saw) == 1 && Bag->GetNumItems(Rod) == 0, TEXT("no second chainsaw, and no rods the player did not carry"));
        Put(Rod, 0);
        for (int32 Slot = 0; Slot < Bag->GetSizeLinear(); ++Slot)
            if (Bag->IsIndexEmpty(Slot))
                Bag->AddStackToIndex(Slot, FInventoryStack(200, Rod));
        RestockOnce(3, 190, 1000, 200);
        Set(RestockStacks, DefaultSettings[RestockStacks]);
        Bag->Empty();
        Put(Inhaler, 10);
        Bag->AddStack(FInventoryStack(3, Inhaler), true);
        Remote->Server_Restock_Implementation();
        Check(Bag->GetNumItems(Inhaler) == 13 && Own(Inhaler) == 0, FString::Printf(TEXT("restocking inhalers: %d carried, %d in the depot"), Bag->GetNumItems(Inhaler), Own(Inhaler)));
        Bag->Empty();
        Check(Box->GetNumItems(Plate) == 400, TEXT("restocking left the container alone"));
    }

    void Give(UClass *Research)
    {
        AFGSchematicManager::Get(World)->GiveAccessToSchematic(Research, nullptr, ESchematicUnlockFlags::Force | ESchematicUnlockFlags::SuppressNarrativeMessages | ESchematicUnlockFlags::BlockTelemetry);
    }
    // The generated content: a build without it would leave everything locked and both keys dead.
    void Content()
    {
        Check(UploadAction && RestockAction, TEXT("both keys are there"));
        UClass *Tree = Load(TEXT("ResearchTree_Hyperdepot"));
        TArray<TSubclassOf<UFGResearchTree>> Trees;
        AFGResearchManager::Get(World)->GetAllResearchTrees(Trees);
        TArray<UClass *> InTree;
        if (Tree)
            for (const UFGResearchTreeNode *Node : UFGResearchTree::GetNodes(Tree))
                InTree.Add(Node->GetNodeSchematic());
        Check(Tree && Trees.Contains(Tree) && InTree.Num() == UE_ARRAY_COUNT(Researches), FString::Printf(TEXT("the MAM has our tree, with %d researches"), InTree.Num()));
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Researches); ++Index)
        {
            UClass *Node = Load(Researches[Index]);
            const TArray<UFGUnlock *> Unlock = Node ? UFGSchematic::GetUnlocks(Node) : TArray<UFGUnlock *>();
            const int32 Costs = Node ? UFGSchematic::GetCost(Node).Num() : 0;
            Check(Node && InTree.Contains(Node) && Unlock.Num() == 1 && Unlock[0] && Costs == (Index == 0 ? 4 : 3),
                  FString::Printf(TEXT("%s: in the tree, %d kinds of item to pay, unlocks %s"), Researches[Index], Costs, *GetNameSafe(Unlock.Num() > 0 ? Unlock[0] : nullptr)));
        }
    }
    void Research()
    {
        Set(SizeMultiplier, 1.f);
        Set(UploadPercent, 100.f);
        for (int32 Boost = 1; Boost <= 4; ++Boost)
            Give(LoadClass<UFGSchematic>(nullptr, *FString::Printf(TEXT("/Game/FactoryGame/Schematics/Research/AlienTech_RS/Research_Alien_CentralUploadBoost_0%d.Research_Alien_CentralUploadBoost_0%d_C"), Boost, Boost)));
        if (HasResearch(Upgrades[0].Research))
            return; // a load; Run has checked they still apply
        Check(Depot->GetCentralStorageTimeToUpload() == 0.25f, FString::Printf(TEXT("the game's own upload research: %.4f s"), Depot->GetCentralStorageTimeToUpload()));
        const TCHAR *const Recipes[] = {TEXT("Recipe_HyperdepotUploader"), TEXT("Recipe_HyperdepotPort")};
        for (int32 Index = 0; Index < 2; ++Index)
        {
            UClass *Recipe = Load(Recipes[Index]);
            const bool bLocked = Recipe && !AFGRecipeManager::Get(World)->IsRecipeAvailable(Recipe);
            if (UClass *Node = Load(Researches[Index]))
                Give(Node);
            Check(bLocked && AFGRecipeManager::Get(World)->IsRecipeAvailable(Recipe), FString::Printf(TEXT("%s unlocks %s"), Researches[Index], Recipes[Index]));
        }
        int32 Stacks = Depot->GetCentralStorageItemStackLimit();
        float Seconds = 0.25f;
        for (const FUpgrade &Upgrade : Upgrades)
        {
            if (UClass *Node = Load(Upgrade.Research))
                Give(Node);
            const bool bSpeed = FCString::Strcmp(Upgrade.Unlock, TEXT("UploadSpeed")) == 0;
            (bSpeed ? Seconds = Seconds / 2.f : Stacks += FCString::Atoi(Upgrade.Amount));
            Check(Depot->GetCentralStorageItemStackLimit() == Stacks && Depot->GetCentralStorageTimeToUpload() == Seconds,
                  FString::Printf(TEXT("%s: %d stacks, %.4f s"), Upgrade.Research, Depot->GetCentralStorageItemStackLimit(), Depot->GetCentralStorageTimeToUpload()));
        }
        Set(SizeMultiplier, 3.f);
        Set(UploadPercent, 50.f);
        Check(Depot->GetCentralStorageItemStackLimit() == Stacks * 3 && Depot->GetCentralStorageTimeToUpload() == Seconds / 2.f,
              FString::Printf(TEXT("with both sliders on top: %d stacks, %.4f s"), Depot->GetCentralStorageItemStackLimit(), Depot->GetCentralStorageTimeToUpload()));
        Set(SizeMultiplier, 1.f);
        Set(UploadPercent, 100.f);
    }

    // Leaves the option the other way round each run, so a run after a restart shows whether it was kept and applied.
    void Menu()
    {
        const FString LeftFile = FPaths::ProjectSavedDir() / TEXT("HyperdepotSelfTestTab.txt");
        const auto Name = [](bool bOn) { return bOn ? TEXT("on") : TEXT("off"); };
        UConfigPropertyBool *Setting = HyperTabSetting(World->GetGameInstance());
        if (!Setting)
            return Check(false, TEXT("no Hyper tab option"));
        const bool bWas = Setting->Value;
        FString Left;
        const bool bEarlier = FFileHelper::LoadFileToString(Left, *LeftFile);
        if (!bEarlier)
            Left = Name(Setting->DefaultValue);
        Check(!Setting->DefaultValue && Left == Name(bWas), FString::Printf(TEXT("the Hyper tab option is %s; %s %s"), Name(bWas), bEarlier ? TEXT("the last run left it") : TEXT("its default is"), *Left));
        for (const TCHAR *Asset : {TEXT("Desc_HyperdepotPort"), TEXT("Desc_HyperdepotUploader")})
            if (UClass *Descriptor = Load(Asset))
            {
                const auto Place = [&] {
                    TArray<TSubclassOf<UFGCategory>> Sections;
                    UFGItemDescriptor::GetSubCategories(Descriptor, Sections);
                    return GetNameSafe(UFGItemDescriptor::GetCategory(Descriptor)) + TEXT(" > ") + (Sections.Num() == 1 ? GetNameSafe(Sections[0]) : FString::FromInt(Sections.Num()));
                };
                const auto Turn = [&](bool bOn) {
                    Setting->Value = bOn;
                    Setting->MarkDirty(); // what the Mods page does
                    return Place();
                };
                const FString Found = Place(), Tab = Turn(true), Inline = Turn(false);
                Check(Tab == GetNameSafe(HyperTab()) + TEXT(" > HyperdepotSubCategory") && Inline != Tab && Found == (bWas ? Tab : Inline) && Turn(bWas) == Found,
                      FString::Printf(TEXT("%s: found in %s; on %s, off %s"), Asset, *Found, *Tab, *Inline));
            }
        Setting->Value = !bWas;
        Setting->MarkDirty();
        FFileHelper::SaveStringToFile(FString(Name(!bWas)), *LeftFile);
    }

    /** Asset built over Old as the build gun does it: the real hologram aimed at Old's side, then the same steps in the same order. */
    static AFGBuildable *BuildOver(AFGBuildable *Old, const FString &Asset, FString &Why)
    {
        UWorld *World = Old->GetWorld();
        FActorSpawnParameters Always;
        Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        UClass *Body = LoadClass<AFGCharacterPlayer>(nullptr, TEXT("/Game/FactoryGame/Character/Player/Char_Player.Char_Player_C"));
        const FTransform At = Old->GetActorTransform();
        auto *By = World->SpawnActor<AFGCharacterPlayer>(Body, At.GetLocation() + FVector(0, 0, 5000), FRotator::ZeroRotator, Always);
        AFGHologram *H = By ? AFGHologram::SpawnHologramFromRecipe(Load(TEXT("Recipe_") + Asset), By, At.GetLocation(), By) : nullptr;
        AFGBuildable *New = nullptr;
        if (H)
        {
            H->UpdateHologramPlacement(FHitResult(Old, Old->FindComponentByClass<UPrimitiveComponent>(), At.GetLocation() + FVector(0, 0, 100), FVector::ForwardVector));
            H->ValidatePlacementAndCost(By->GetInventory());
            TArray<TSubclassOf<UFGConstructDisqualifier>> Against;
            H->GetConstructDisqualifiers(Against);
            for (const TSubclassOf<UFGConstructDisqualifier> &Each : Against)
                if (!Each->GetName().Contains(TEXT("Unaffordable")) && !Each->GetName().Contains(TEXT("Initializing"))) // the test player carries nothing, and the hologram is a frame old
                    Why += Each->GetName() + TEXT(" ");
            if (H->GetUpgradedActor() == Old && Why.IsEmpty())
            {
                IFGDismantleInterface::Execute_PreUpgrade(Old);
                TArray<AActor *> Children;
                New = Cast<AFGBuildable>(H->Construct(Children, FNetConstructionID()));
                if (New)
                {
                    IFGDismantleInterface::Execute_Upgrade(Old, New);
                    IFGDismantleInterface::Execute_Dismantle(Old);
                }
            }
            else
                Why += FString::Printf(TEXT("%s aims at %s"), *H->GetClass()->GetName(), *GetNameSafe(H->GetUpgradedActor()));
            H->Destroy();
        }
        if (By)
            By->Destroy();
        return New && New->GetActorTransform().Equals(At, .1f) ? New : nullptr;
    }
    void Upgrade()
    {
        auto *Old = Build<AFGCentralStorageContainer>(UploaderClass->GetSuperClass(), 4000.f);
        FString Why;
        AFGBuildable *New = BuildOver(Old, TEXT("HyperdepotUploader"), Why);
        Check(New && New->GetClass() == UploaderClass, FString::Printf(TEXT("Hyper Uploader built over the game's: %s %s"), *GetNameSafe(New), *Why));
        if (New)
            New->Destroy();
    }

    // Mid-upload, with the depot full and a port holding some on top.
    void Leave()
    {
        Set(FromContainers, 1.f);
        Put(Rod, 0);
        Put(Plate, Depot->GetCentralStorageItemLimit(Plate));
        auto *Port = Build<AFGBuildableSplitterSmart>(PortClass, 3000.f);
        FSplitterSortRule Rule;
        Rule.ItemClass = Plate;
        Rule.OutputIndex = 0;
        Port->SetSortRules({Rule});
        Mod->Tick(0.01f);
        Put(Plate, Depot->GetCentralStorageItemLimit(Plate));
        Box->Empty();
        Box->AddStack(FInventoryStack(134, Plate), true);
        Box->AddStack(FInventoryStack(FMath::Min(Depot->GetCentralStorageItemLimit(Rod), 4000), Rod), true);
        Remote->Server_ToggleUpload_Implementation(BoxActor);
        Check(Remote->Uploading == BoxActor, TEXT("left uploading, to save now: ") + State());
        FFileHelper::SaveStringToFile(State(), *StateFile());
    }

    void All()
    {
        FString Start;
        for (float Value : CurrentSettings)
            Start += FString::Printf(TEXT(" %.0f"), Value);
        int32 PortCount = 0;
        for (TActorIterator<AFGBuildableSplitterSmart> It(World, PortClass); It; ++It)
            PortCount += It->GetSortRules().Num() > 0;
        for (const TCHAR *Asset : {TEXT("Recipe_HyperdepotUploader"), TEXT("Recipe_HyperdepotPort")})
            if (UClass *Recipe = Load(Asset); Recipe && AFGRecipeManager::Get(World)->IsRecipeAvailable(Recipe))
                Start += FString(TEXT(", ")) + Asset;
        UE_LOG(LogHyperdepot, Display, TEXT("SELFTEST start, settings:%s; %d plates in the depot, %d ports with rules"), *Start, Own(Plate), PortCount);
        if (FString Left; FFileHelper::LoadFileToString(Left, *StateFile()))
        {
            IFileManager::Get().Delete(*StateFile());
            for (int32 Index = 0; Index < SettingCount; ++Index)
                Set(ESetting(Index), DefaultSettings[Index]);
            Check(State() == Left, FString::Printf(TEXT("loaded a save from the middle of an upload: %s (%d and %d in the depot, which has room for %d stacks); saved %s"), *State(),
                                                   Own(Plate), Own(Rod), Depot->GetCentralStorageItemStackLimit(), *Left));
        }
        for (int32 Index = 0; Index < SettingCount; ++Index)
            Set(ESetting(Index), DefaultSettings[Index]);
        // Whatever an earlier run left.
        for (TActorIterator<AFGBuildableSplitterSmart> It(World); It; ++It)
            It->Destroy();
        for (TActorIterator<AFGBuildableStorage> It(World); It; ++It)
            It->Destroy();
        for (TActorIterator<AFGCrate> It(World); It; ++It)
            It->Destroy();
        Mod->Tick(0.01f);
        Put(Plate, 0);
        Put(Rod, 0);
        Mod->Tick(0.01f);
        Put(Plate, 0);

        Check(Saw && Inhaler && StorageClass && PortClass && UploaderClass, TEXT("found the chainsaw, the inhaler, the container and both buildings"));
        Player = Join(Controller, 0.f);
        if (!Controller || !Player || !Saw || !Inhaler || !StorageClass || !PortClass || !UploaderClass)
            return Check(false, TEXT("cannot go on"));
        Remote = Ours(Controller);
        Bag = Player->GetInventory();
        Bag->Empty();
        BoxActor = Build<AFGBuildableStorage>(StorageClass, 800.f);
        Box = BoxActor->GetStorageInventory();
        Check(Remote && RemoteOf(Player) == Remote && Remote->GetOwnerPlayerCharacter() == Player, TEXT("a player, with our remote call object"));
        if (!Remote)
            return;
        Box->AddStack(FInventoryStack(10, Plate), true);
        if (!MayUpload(Player))
        {
            Remote->Server_ToggleUpload_Implementation(BoxActor);
            Check(!Remote->Uploading, TEXT("no upload without an upload slot"));
            RestockOnce(1, 10, 100, 110); // that needs none
            Bag->Empty();
            Unlocks->UnlockCentralStorageUploadSlots(5);
        }
        Check(MayUpload(Player), TEXT("the player has an upload slot"));
        Check(!Mod->Panel, TEXT("no panel on a dedicated server"));
        Check(BarFill(0., 4.f) == 0.f && BarFill(1., 4.f) == .25f && BarFill(9., 4.f) == 1.f && BarFill(0., .25f) == 1.f, TEXT("the bar fills for each item, and stays full at high rates"));

        Menu();
        Settings();
        for (const bool bContainers : {true, false})
            for (const float Keep : {0.f, DefaultSettings[PortKeepPercent], 90.f})
                PortFloor(Keep, bContainers);
        PortGivesBack();
        ContainerUpload();
        for (const int32 Room : {200, 100, 0})
            UploaderSinks(Room);
        InventoryUpload();
        Interruptions();
        Restock();
        Content();
        HyperCosts::Test(World, CostsKey, UE_ARRAY_COUNT(Researches) + 2, [this](bool bPass, const FString &What) { Check(bPass, What); });
        Upgrade();
        Research();
        Leave();
    }

    static void Run(AHyperdepotSubsystem *Mod)
    {
        FHyperdepotSelfTest Test{Mod};
        Test.All();
        UE_LOG(LogHyperdepot, Display, TEXT("SELFTEST done, %d passed, %d failed"), Test.Passes, Test.Failures);
    }
};
