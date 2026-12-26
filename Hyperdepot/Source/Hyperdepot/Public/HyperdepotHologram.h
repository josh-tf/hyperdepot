#pragma once
#include "CoreMinimal.h"
#include "Buildables/FGCentralStorageContainer.h"
#include "Hologram/FGStackableStorageHologram.h"
#include "HyperdepotHologram.generated.h"

/** A Hyper Uploader that can be built over the game's uploader: aimed at its side it replaces it, at its top it stacks. The game moves the
 * belts; what was still inside comes back with the refund. */
UCLASS()
class HYPERDEPOT_API AHyperdepotUploaderHologram : public AFGStackableStorageHologram
{
    GENERATED_BODY()
  public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty> &OutLifetimeProps) const override;
    virtual bool IsValidHitResult(const FHitResult &Hit) const override;
    virtual bool TryUpgrade(const FHitResult &Hit) override;
    virtual AActor *GetUpgradedActor() const override { return mUpgradeTarget; }
    virtual bool CanNudgeHologram() const override { return !mUpgradeTarget && Super::CanNudgeHologram(); }

  private:
    AFGCentralStorageContainer *TargetOf(const FHitResult &Hit) const;
    /** CustomSerialization sends it to the server with the build, as the game's own holograms do theirs. */
    UPROPERTY(Replicated, CustomSerialization)
    TObjectPtr<AFGCentralStorageContainer> mUpgradeTarget;
};
