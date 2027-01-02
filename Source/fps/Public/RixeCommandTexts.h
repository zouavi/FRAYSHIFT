// Answers of the typed commands /profil, /block and /join (usage only), and of the invitation address check, that the
// shared catalogue (Content/Localization) does not hold. They follow the language of the game, English when it has no
// column here.
// Commands, sub-commands, addresses and codes are the same in every language.
#pragma once

#include "CoreMinimal.h"
#include "RixeReportTexts.h"

namespace RixeCommandTexts
{
	/** The text of Key; "{0}" is filled by the caller. An unknown key gives itself back. Any thread. */
	FPS_API const TCHAR* Get(const TCHAR* Key, RixeReportTexts::ELang Language);

	/** The same in the language of the game now. Game thread. */
	FPS_API const TCHAR* Get(const TCHAR* Key);
}
