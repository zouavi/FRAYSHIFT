// Texts of the files the player keeps or sends by hand: the bug report (spec 69) and the statistics export (spec 65).
// They follow the language chosen in the game, English when it has no column here. They are kept apart from the shared
// catalogue (Content/Localization) and are read as plain strings, so a file can be written outside the game thread.
#pragma once

#include "CoreMinimal.h"

namespace RixeReportTexts
{
	enum class ELang : uint8 { En, Fr, ZhHans, Ja, Count };

	/** The language of the game now. Game thread. */
	FPS_API ELang Current();

	/** The text of Key; "{0}" is filled by the caller. An unknown key gives itself back. Any thread. */
	FPS_API const TCHAR* Get(const TCHAR* Key, ELang Language);
}
