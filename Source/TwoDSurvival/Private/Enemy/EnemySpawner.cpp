// Fill out your copyright notice in the Description page of Project Settings.

#include "Enemy/EnemySpawner.h"
#include "Enemy/EnemyBase.h"
#include "World/TimeManager.h"
#include "Character/BaseCharacter.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

#if WITH_EDITOR
#include "Components/ArrowComponent.h"
#endif

AEnemySpawner::AEnemySpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

#if WITH_EDITORONLY_DATA
	// Red arrow — distinguishes enemy spawners from world-event spawn points (orange) and exit points (blue/cyan).
	EditorArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("EditorArrow"));
	if (EditorArrow)
	{
		EditorArrow->SetupAttachment(RootComponent);
		EditorArrow->ArrowColor          = FColor(220, 30, 30);
		EditorArrow->ArrowSize           = 2.f;
		EditorArrow->bIsScreenSizeScaled = true;
		EditorArrow->SetHiddenInGame(true);
	}
#endif
}

void AEnemySpawner::BeginPlay()
{
	Super::BeginPlay();

	if (EnemyPool.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[EnemySpawner '%s'] EnemyPool is empty — spawner does nothing."), *SpawnerID.ToString());
		return;
	}

	CacheTimeManager();

	if (ATimeManager* TM = TimeManagerRef.Get())
	{
		TM->OnDayPhaseChanged.AddDynamic(this, &AEnemySpawner::HandleDayPhaseChanged);
	}

	if (bSpawnOnBeginPlay && IsPhaseActive())
	{
		// Bypass player-distance gate on the initial fill — sublevel just streamed in,
		// the player has had no chance to see anything yet.
		for (int32 i = 0; i < MaxAlive; ++i)
		{
			SpawnOne();
		}
	}

	GetWorldTimerManager().SetTimer(MaintenanceTimer, this, &AEnemySpawner::MaintainPopulation,
		MaintenanceInterval, /*bLoop=*/true);
}

void AEnemySpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(MaintenanceTimer);

	if (ATimeManager* TM = TimeManagerRef.Get())
	{
		TM->OnDayPhaseChanged.RemoveDynamic(this, &AEnemySpawner::HandleDayPhaseChanged);
	}

	Super::EndPlay(EndPlayReason);
}

void AEnemySpawner::CacheTimeManager()
{
	for (TActorIterator<ATimeManager> It(GetWorld()); It; ++It)
	{
		TimeManagerRef = *It;
		return;
	}
}

bool AEnemySpawner::IsPhaseActive() const
{
	if (ActivePhase == ESpawnerPhase::Always) return true;

	const ATimeManager* TM = TimeManagerRef.Get();
	if (!TM) return true; // No time manager → behave as Always.

	const bool bNight = TM->IsNight();
	return (ActivePhase == ESpawnerPhase::NightOnly) ? bNight : !bNight;
}

bool AEnemySpawner::IsPlayerFarEnough() const
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player) return true;

	const float DistSq = FVector::DistSquared(Player->GetActorLocation(), GetActorLocation());
	return DistSq >= (MinPlayerDistance * MinPlayerDistance);
}

void AEnemySpawner::CullStaleRefs()
{
	const int32 PrevNum = ActiveEnemies.Num();
	ActiveEnemies.RemoveAll([](const TWeakObjectPtr<AEnemyBase>& Ptr) { return !Ptr.IsValid(); });

	if (ActiveEnemies.Num() < PrevNum)
	{
		// A slot opened up — start the respawn cooldown from this moment.
		NextRespawnReadyTime = GetWorld()->GetTimeSeconds() + RespawnDelaySeconds;
	}
}

void AEnemySpawner::MaintainPopulation()
{
	CullStaleRefs();

	if (!IsPhaseActive()) return;
	if (ActiveEnemies.Num() >= MaxAlive) return;
	if (GetWorld()->GetTimeSeconds() < NextRespawnReadyTime) return;
	if (!IsPlayerFarEnough()) return;

	SpawnOne();
}

AEnemyBase* AEnemySpawner::SpawnOne()
{
	if (EnemyPool.IsEmpty()) return nullptr;

	TSubclassOf<AEnemyBase> ChosenClass = EnemyPool[FMath::RandRange(0, EnemyPool.Num() - 1)];
	if (!ChosenClass) return nullptr;

	const float OffsetX = FMath::FRandRange(-SpawnRadius, SpawnRadius);
	const FVector Loc = GetActorLocation() + FVector(OffsetX, 0.f, 0.f);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Params.Owner = this;

	AEnemyBase* Spawned = GetWorld()->SpawnActor<AEnemyBase>(ChosenClass, Loc, GetActorRotation(), Params);
	if (Spawned)
	{
		ActiveEnemies.Add(Spawned);
	}
	return Spawned;
}

void AEnemySpawner::HandleDayPhaseChanged(bool bIsNight)
{
	const bool bNowActive = IsPhaseActive();

	if (!bNowActive && bDespawnOnPhaseEnd)
	{
		DespawnAll();
		return;
	}

	if (bNowActive)
	{
		// Reset cooldown so phase-start spawns aren't blocked by a stale timer.
		NextRespawnReadyTime = 0.f;
	}
}

void AEnemySpawner::DespawnAll()
{
	for (TWeakObjectPtr<AEnemyBase>& Ptr : ActiveEnemies)
	{
		if (AEnemyBase* E = Ptr.Get())
		{
			E->Destroy();
		}
	}
	ActiveEnemies.Reset();
}
