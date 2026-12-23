#pragma once
#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

namespace SixPort
{
// Build-menu and hologram assets are assigned after native defaults are created.
// Hold these few shared assets through map loading and garbage collection.
template<class T>
T* BuildAsset(const FString& Folder,const FString& Name)
{
    static TMap<FString,TStrongObjectPtr<T>> Kept;
    const FString Key=Folder+Name;
    auto& Entry=Kept.FindOrAdd(Key);
    if(!Entry.IsValid()) Entry.Reset(LoadObject<T>(nullptr,*(Key+TEXT(".")+Name)));
    return Entry.Get();
}
}

