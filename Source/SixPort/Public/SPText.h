#pragma once
#include "CoreMinimal.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"

namespace SixPort
{
inline bool Chinese()
{
    return FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName()==TEXT("zh");
}
inline FString Language(const TCHAR* CN,const TCHAR* EN)
{
    return Chinese()?CN:EN;
}
inline FText Translate(const TCHAR* CN,const TCHAR* EN)
{
    return FText::FromString(Language(CN,EN));
}
}

