// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemySpawner.generated.h"

class AEnemyBase;
class ATimeManager;
class ABaseCharacter;
class UArrowComponent;

UENUM(BlueprintType)
enum class ESpawnerPhase : uint8
{
	Always   UMETA(DisplayName = "Always"),
	DayOnly  UMETA(DisplayName = "Day Only"),
	NightOnly UMETA(DisplayName = "Night Only"),
};

/**
 * World-placed enemy spawner.
 *
 * Place one or more BP_EnemySpawner actors in a street sublevel. Each spawner
 * maintains up to MaxAlive enemies picked randomly from EnemyPool, scattered
 * on the X axis within SpawnRadius of the spawner location. Enemies that die
 * are detected on the next maintenance tick (when their actor reference goes
 * stale) and respawned after RespawnDelaySeconds.
 *
 * Spawning is suppressed while the player is within MinPlayerDistance so
 * enemies never pop into view. Day-phase gating (ActivePhase) hooks into
 * ATimeManager::OnDayPhaseChanged — useful for nocturnal pools.
 *
 * Blueprint child BP_EnemySpawner:
 *   - Fill EnemyPool with one or more AEnemyBase Blueprint classes.
 *   - Set MaxAlive, SpawnRadius, ActivePhase, RespawnDelaySeconds.
 *   - Place instances in the street sublevel.
 */
UCLASS()
class TWODSURVIVAL_API AEnemySpawner : public AActor
{
	GENERATED_BODY()

public:
	AEnemySpawner();

	/** Optional label, for your own reference in the level outliner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner")
	FName SpawnerID = NAME_None;

	/** Enemy classes eligible to spawn here. One is chosen at random per spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner")
	TArray<TSubclassOf<AEnemyBase>> EnemyPool;

	/** How many enemies this spawner tries to keep alive at all times. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner", meta = (ClampMin = "1"))
	int32 MaxAlive = 1;

	/** X-axis radius (cm) around the spawner within which enemies appear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner", meta = (ClampMin = "0.0"))
	float SpawnRadius = 300.f;

	/** Day-phase restriction. NightOnly enemies stop spawning at dawn and despawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner")
	ESpawnerPhase ActivePhase = ESpawnerPhase::Always;

	/** Seconds the spawner waits after a death before attempting to refill the slot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner", meta = (ClampMin = "0.0"))
	float RespawnDelaySeconds = 30.f;

	/**
	 * Spawning is blocked while the player is within this distance (cm).
	 * Stops enemies popping into view when the player is watching.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner", meta = (ClampMin = "0.0"))
	float MinPlayerDistance = 1500.f;

	/** If true, the spawner fills to MaxAlive immediately on BeginPlay (subject to phase + distance). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner")
	bool bSpawnOnBeginPlay = true;

	/** Maintenance interval (seconds). The spawner checks alive count + respawn timers this often. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner", meta = (ClampMin = "0.5"))
	float MaintenanceInterval = 5.f;

	/** If true, NightOnly spawners destroy their live enemies at dawn (and vice versa). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawner")
	bool bDespawnOnPhaseEnd = true;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	TArray<TWeakObjectPtr<AEnemyBase>> ActiveEnemies;

	TWeakObjectPtr<ATimeManager> TimeManagerRef;

	FTimerHandle MaintenanceTimer;

	/** World seconds at which the next spawn becomes eligible (after the most recent death). */
	float NextRespawnReadyTime = 0.f;

	/** Periodic check: cull dead refs, respect cooldown, fill toward MaxAlive. */
	UFUNCTION()
	void MaintainPopulation();

	/** Bound to ATimeManager::OnDayPhaseChanged — refills or culls when phase flips. */
	UFUNCTION()
	void HandleDayPhaseChanged(bool bIsNight);

	/** True when ActivePhase matches the current time-of-day. */
	bool IsPhaseActive() const;

	/** True when the local player is far enough away to allow a discreet spawn. */
	bool IsPlayerFarEnough() const;

	/** Spawns one enemy from the pool at a random X-offset. Returns the actor or null. */
	AEnemyBase* SpawnOne();

	/** Removes nullified weak pointers (enemies that finished their death-destroy timer). */
	void CullStaleRefs();

	/** Despawns all live enemies (used when day phase ends, if bDespawnOnPhaseEnd). */
	void DespawnAll();

	/** Caches the world's ATimeManager — null if none placed. */
	void CacheTimeManager();

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UArrowComponent> EditorArrow;
#endif
};
