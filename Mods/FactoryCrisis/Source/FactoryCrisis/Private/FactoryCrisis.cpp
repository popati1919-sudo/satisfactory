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
#include "Misc/Guid.h"
#include "Misc/DateTime.h"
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
    bool bInitialized = false;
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
    FString Session = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FString LastCommand, LastResult;
    TSharedPtr<FJsonObject> Saved;
};
}
class FFactoryCrisisModule final : public IModuleInterface {
    FTSTicker::FDelegateHandle TickHandle;
    TMap<TWeakObjectPtr<UWorld>, FState> Worlds;
    FString Path;
    bool bEffects = false;
    FString Profile;
    FString WearPath;
    bool bControls = false;
    static bool ReadJson(const FString& File,TSharedPtr<FJsonObject>& Out) {
        FString Raw; if(!FFileHelper::LoadFileToString(Raw,*File)) return false;
        return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw),Out) && Out.IsValid();
    }
    static void WriteJson(const FString& File,const TSharedRef<FJsonObject>& Root) {
        FString Raw; auto Writer=TJsonWriterFactory<>::Create(&Raw);
        if(FJsonSerializer::Serialize(Root,Writer) && FFileHelper::SaveStringToFile(Raw,*(File+TEXT(".tmp")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) IFileManager::Get().Move(*File,*(File+TEXT(".tmp")),true);
    }
    void SaveWear(FState& S) {
        if(WearPath.IsEmpty()) return;
        auto Root=MakeShared<FJsonObject>();
        for(auto& Pair:S.Machines) if(AActor* A=Pair.Key.Get()) Root->SetNumberField(A->GetPathName(),Pair.Value.Wear);
        WriteJson(WearPath,Root);
    }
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
    void Commands(FState& S,double Now) {
        if(!bControls) return;
        const FString File=FPaths::Combine(FPaths::GetPath(Path),TEXT("command.json"));
        TSharedPtr<FJsonObject> J;
        if(!ReadJson(File,J)) return;
        if(!IFileManager::Get().Delete(*File,false,true)) return;
        FString Id,Session,Action,Target; double Expires=0;
        if(!J->TryGetStringField(TEXT("id"),Id) || !J->TryGetStringField(TEXT("session"),Session) ||
           !J->TryGetStringField(TEXT("action"),Action) || !J->TryGetNumberField(TEXT("expires"),Expires)) return;
        if(Session!=S.Session || Id==S.LastCommand || Expires<FDateTime::UtcNow().ToUnixTimestamp() || Expires>FDateTime::UtcNow().ToUnixTimestamp()+60) return;
        S.LastCommand=Id; S.LastResult=TEXT("Commande refusée");
        if(Action==TEXT("event")) {
            Event(S,Now); S.Next=Now+Interval; S.LastResult=TEXT("Événement demandé"); return;
        }
        J->TryGetStringField(TEXT("target"),Target);
        for(auto& Pair:S.Machines) {
            AActor* A=Pair.Key.Get(); if(!A || A->GetPathName()!=Target) continue;
            FMachine& M=Pair.Value;
            if(Action==TEXT("repair")) {
                Restore(A,M);
                if(M.bPausedByUs) { S.LastResult=TEXT("Restauration impossible"); return; }
                M.Wear=0; S.LastResult=TEXT("Maintenance effectuée");
            } else if(Action==TEXT("pause") && bEffects && M.End<=0) {
                bool P=false;
                if(ReadPaused(A,P) && !P && SetPaused(A,true)) {
                    M.bPausedByUs=true; M.End=Now+120; M.Incident=TEXT("Pause manuelle"); S.LastResult=TEXT("Pause 120 secondes");
                }
            } else if(Action==TEXT("resume") && M.bPausedByUs) {
                Restore(A,M); S.LastResult=M.bPausedByUs?TEXT("Restauration impossible"):TEXT("Reprise effectuée");
            }
            S.History.Insert(S.LastResult+TEXT(" — ")+A->GetName(),0);
            if(S.History.Num()>50) S.History.SetNum(50);
            return;
        }
    }
    void Export(FState& S,double Now) {
        auto Root=MakeShared<FJsonObject>();
        Root->SetStringField(TEXT("mode"),TEXT("live"));
        Root->SetStringField(TEXT("session"),S.Session);
        Root->SetBoolField(TEXT("controls"),bControls);
        Root->SetStringField(TEXT("profile"),Profile);
        Root->SetStringField(TEXT("last_command"),S.LastCommand);
        Root->SetStringField(TEXT("last_result"),S.LastResult);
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
            J->SetStringField(TEXT("key"),A->GetPathName());
            const FVector Location=A->GetActorLocation()/100.0;
            J->SetNumberField(TEXT("x"),Location.X); J->SetNumberField(TEXT("y"),Location.Y); J->SetNumberField(TEXT("z"),Location.Z);
            bool Paused=false; if(ReadPaused(A,Paused)) J->SetBoolField(TEXT("paused"),Paused);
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
            if(S.Next==0) { S.Next=Now+Interval; S.LastScan=Now-5; if(!WearPath.IsEmpty()) ReadJson(WearPath,S.Saved); }
            if(Now-S.LastScan<5) continue;
            const double Elapsed=FMath::Clamp(Now-S.LastScan,0.0,10.0); S.LastScan=Now;
            for(TActorIterator<AActor> I(W);I;++I) {
                AActor* A=*I; if(!IsValid(A)||!IsManufacturer(A)) continue;
                FMachine& M=S.Machines.FindOrAdd(TWeakObjectPtr<AActor>(A));
                if(!M.bInitialized) {
                    double Old=0; if(S.Saved.IsValid()) S.Saved->TryGetNumberField(A->GetPathName(),Old);
                    M.Wear=FMath::Clamp(Old,0.0,100.0); M.bInitialized=true;
                }
                bool Paused=false;
                if(!ReadPaused(A,Paused) || !Paused) M.Wear=FMath::Min(100.0,M.Wear+Elapsed/180.0);
            }
            for(auto It=S.Machines.CreateIterator();It;++It) {
                if(!It.Key().IsValid()) { It.RemoveCurrent(); continue; }
                if(It.Value().End>0 && Now>=It.Value().End) Restore(It.Key().Get(),It.Value());
            }
            if(Now>=S.Next) { Event(S,Now); S.Next=Now+Interval; }
            Commands(S,Now);
            Export(S,Now); SaveWear(S);
        }
        return true;
    }
public:
    void StartupModule() override {
        bEffects=FParse::Param(FCommandLine::Get(),TEXT("FactoryCrisisExperimentalEffects"));
        Path=FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("FactoryCrisis/status.json")));
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
        bControls=FParse::Param(FCommandLine::Get(),TEXT("FactoryCrisisWebControls"));
        FParse::Value(FCommandLine::Get(),TEXT("FactoryCrisisProfile="),Profile);
        bool Valid=!Profile.IsEmpty() && Profile.Len()<=48;
        for(TCHAR Ch:Profile) if(!((Ch>=TEXT('a') && Ch<=TEXT('z')) || (Ch>=TEXT('A') && Ch<=TEXT('Z')) || (Ch>=TEXT('0') && Ch<=TEXT('9')) || Ch==TEXT('_') || Ch==TEXT('-'))) Valid=false;
        if(Valid) WearPath=FPaths::Combine(FPaths::GetPath(Path),TEXT("wear-")+Profile+TEXT(".json")); else Profile.Reset();
        UE_LOG(LogFactoryCrisis,Log,TEXT("Snapshot: %s"),*Path);
        TickHandle=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this,&FFactoryCrisisModule::Tick),1.0f);
    }
    void ShutdownModule() override {
        FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
        for(auto& World:Worlds) { if(World.Key.IsValid()) SaveWear(World.Value); for(auto& Pair:World.Value.Machines) Restore(Pair.Key.Get(),Pair.Value); }
        Worlds.Empty();
    }
};
IMPLEMENT_MODULE(FFactoryCrisisModule,FactoryCrisis)
