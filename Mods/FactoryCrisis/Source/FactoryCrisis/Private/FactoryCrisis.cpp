#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "UObject/UnrealType.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogFactoryCrisis, Log, All);
namespace {
constexpr double Interval = 900.0;
constexpr int MaxTargets = 12;
struct FMachine {
    double Wear = 0;
    double End = 0;
    bool bPausedByUs = false;
    FString Incident;
};
bool IsManufacturer(AActor* A) {
    for (UClass* C = A->GetClass(); C; C = C->GetSuperClass())
        if (C->GetName() == TEXT("FGBuildableManufacturer")) return true;
    return false;
}
// Only invoke exact, verified-at-runtime bool signatures. No raw property writes.
bool ReadPaused(AActor* A, bool& Out) {
    UFunction* F = A->FindFunction(TEXT("IsProductionPaused"));
    if (!F) F = A->FindFunction(TEXT("GetIsProductionPaused"));
    if (!F || F->NumParms != 1) return false;
    FBoolProperty* P = CastField<FBoolProperty>(F->GetReturnProperty());
    if (!P) return false;
    TArray<uint8> Params; Params.SetNumZeroed(F->ParmsSize);
    A->ProcessEvent(F, Params.GetData());
    Out = P->GetPropertyValue_InContainer(Params.GetData());
    return true;
}
bool SetPaused(AActor* A, bool Value) {
    UFunction* F = A->FindFunction(TEXT("SetIsProductionPaused"));
    if (!F || F->NumParms != 1 || F->GetReturnProperty()) return false;
    for (TFieldIterator<FProperty> It(F); It; ++It) {
        if (!It->HasAnyPropertyFlags(CPF_Parm)) continue;
        FBoolProperty* P = CastField<FBoolProperty>(*It);
        if (!P || P->HasAnyPropertyFlags(CPF_OutParm | CPF_ReturnParm)) return false;
        TArray<uint8> Params; Params.SetNumZeroed(F->ParmsSize);
        P->SetPropertyValue_InContainer(Params.GetData(), Value);
        A->ProcessEvent(F, Params.GetData());
        bool Actual = false;
        return ReadPaused(A, Actual) && Actual == Value;
    }
    return false;
}
struct FState {
    double Next = 0, LastScan = 0;
    TMap<TWeakObjectPtr<AActor>, FMachine> Machines;
    TArray<FString> History;
};
}
class FFactoryCrisisModule final : public IModuleInterface {
    FTSTicker::FDelegateHandle TickHandle;
    TMap<TWeakObjectPtr<UWorld>, FState> Worlds;
    FString Path;
    bool bEffects = false;
    void Restore(AActor* A, FMachine& M) {
        if (M.bPausedByUs && IsValid(A) && !SetPaused(A,false)) {
            UE_LOG(LogFactoryCrisis, Warning, TEXT("Could not restore %s; inspect manually"), *A->GetName());
            return;
        }
        M.bPausedByUs = false;
        M.Incident.Reset(); M.End = 0;
    }
    void Event(FState& S, double Now) {
        TArray<TWeakObjectPtr<AActor>> Choices;
        for (auto& Pair : S.Machines) {
            if (Pair.Key.IsValid() && Pair.Value.End <= 0) Choices.Add(Pair.Key);
        }
        if (Choices.IsEmpty()) return;
        const int Roll = FMath::RandRange(1,100);
        const FString Type = Roll <= 55 ? TEXT("Panne mécanique") : Roll <= 85 ? TEXT("Surchauffe") : TEXT("Incident électrique");
        const int Count = FMath::Clamp(FMath::CeilToInt(Choices.Num()*0.10),1,MaxTargets);
        for(int i=0;i<Count && !Choices.IsEmpty();++i) {
            int Pick=FMath::RandRange(0,Choices.Num()-1);
            // Wear biases selection while retaining randomness.
            int Other=FMath::RandRange(0,Choices.Num()-1);
            if(S.Machines.FindChecked(Choices[Other]).Wear > S.Machines.FindChecked(Choices[Pick]).Wear) Pick=Other;
            auto Key=Choices[Pick]; Choices.RemoveAtSwap(Pick);
            AActor* A=Key.Get(); if(!IsValid(A)) continue;
            FMachine& M=S.Machines.FindChecked(Key);
            M.Incident=Type; M.End=Now+FMath::RandRange(90,180);
            bool Paused=false;
            if(bEffects && ReadPaused(A,Paused) && !Paused) {
                M.bPausedByUs=SetPaused(A,true);
            }
            S.History.Insert(Type+TEXT(" — ")+A->GetName(),0);
            if(S.History.Num()>50) S.History.SetNum(50);
        }
        UE_LOG(LogFactoryCrisis, Log, TEXT("%s : %d machines ciblées"),*Type,Count);
    }
    void Export(FState& S,double Now) {
        auto Root=MakeShared<FJsonObject>();
        Root->SetStringField(TEXT("mode"),TEXT("live"));
        Root->SetStringField(TEXT("difficulty"),TEXT("hard"));
        Root->SetBoolField(TEXT("experimental_effects"),bEffects);
        Root->SetNumberField(TEXT("next_event_seconds"),FMath::Max(0.0,S.Next-Now));
        TArray<TSharedPtr<FJsonValue>> Rows, History;
        int Active=0;
        for(auto& Pair:S.Machines) {
            AActor* A=Pair.Key.Get(); if(!IsValid(A)) continue;
            const FMachine& M=Pair.Value;
            auto J=MakeShared<FJsonObject>();
            J->SetStringField(TEXT("id"),A->GetName());
            J->SetStringField(TEXT("type"),A->GetClass()->GetName());
            J->SetNumberField(TEXT("wear"),M.Wear);
            J->SetStringField(TEXT("incident"),M.Incident);
            J->SetBoolField(TEXT("effect_applied"),M.bPausedByUs);
            J->SetNumberField(TEXT("remaining_seconds"),FMath::Max(0.0,M.End-Now));
            if(M.End>0) ++Active;
            Rows.Add(MakeShared<FJsonValueObject>(J));
        }
        for(const FString& H:S.History) History.Add(MakeShared<FJsonValueString>(H));
        Root->SetArrayField(TEXT("machines"),Rows);
        Root->SetArrayField(TEXT("history"),History);
        Root->SetNumberField(TEXT("active_incidents"),Active);
        FString Json;
        auto Writer=TJsonWriterFactory<>::Create(&Json);
        if(FJsonSerializer::Serialize(Root,Writer) && FFileHelper::SaveStringToFile(Json,*(Path+TEXT(".tmp")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            IFileManager::Get().Move(*Path,*(Path+TEXT(".tmp")),true);
    }
    bool Tick(float) {
        for(auto It=Worlds.CreateIterator();It;++It) if(!It.Key().IsValid()) It.RemoveCurrent();
        if(!GEngine) return true;
        for(const FWorldContext& C:GEngine->GetWorldContexts()) {
            UWorld* W=C.World();
            if(!W || W->WorldType!=EWorldType::Game || !W->HasBegunPlay() || W->GetNetMode()==NM_Client || !W->GetAuthGameMode()) continue;
            FState& S=Worlds.FindOrAdd(TWeakObjectPtr<UWorld>(W));
            double Now=W->GetTimeSeconds();
            if(S.Next==0) { S.Next=Now+Interval; S.LastScan=Now-5; }
            if(Now-S.LastScan<5) continue;
            const double Elapsed=FMath::Clamp(Now-S.LastScan,0.0,10.0); S.LastScan=Now;
            for(TActorIterator<AActor> I(W);I;++I) {
                AActor* A=*I; if(!IsValid(A)||!IsManufacturer(A)) continue;
                FMachine& M=S.Machines.FindOrAdd(TWeakObjectPtr<AActor>(A));
                M.Wear=FMath::Min(100.0,M.Wear+Elapsed/180.0);
            }
            for(auto It=S.Machines.CreateIterator();It;++It) {
                if(!It.Key().IsValid()) { It.RemoveCurrent(); continue; }
                if(It.Value().End>0 && Now>=It.Value().End) Restore(It.Key().Get(),It.Value());
            }
            if(Now>=S.Next) { Event(S,Now); S.Next=Now+Interval; }
            Export(S,Now);
        }
        return true;
    }
public:
    void StartupModule() override {
        bEffects=FParse::Param(FCommandLine::Get(),TEXT("FactoryCrisisExperimentalEffects"));
        Path=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("FactoryCrisis/status.json")));
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
        UE_LOG(LogFactoryCrisis,Log,TEXT("Snapshot: %s"),*Path);
        TickHandle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this,&FFactoryCrisisModule::Tick),1.0f);
    }
    void ShutdownModule() override {
        FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
        for(auto& World:Worlds) for(auto& Pair:World.Value.Machines) Restore(Pair.Key.Get(),Pair.Value);
        Worlds.Empty();
    }
};
IMPLEMENT_MODULE(FFactoryCrisisModule,FactoryCrisis)
