// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "HAL/PlatformTime.h"
#include "SodiumTestObjects.generated.h"

UCLASS(NotBlueprintable, NotBlueprintType, HideDropdown)
class USodiumTestSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString PlayerName;

	UPROPERTY()
	int32 Score = 0;
};

/** Receives the results of async actions. */
UCLASS(NotBlueprintable, NotBlueprintType)
class USodiumTestReceiver : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void TextSucceeded(const FString& Result) { bDone = true; bSucceeded = IsInGameThread(); Text = Result; }

	UFUNCTION()
	void TextFailed(const FString& Result) { bDone = true; }

	UFUNCTION()
	void Succeeded() { bDone = true; bSucceeded = IsInGameThread(); }

	UFUNCTION()
	void Failed() { bDone = true; }

	bool bDone = false;
	bool bSucceeded = false;
	FString Text;
	double CreationTime = FPlatformTime::Seconds();
};
