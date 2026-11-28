// Translations.
//
// The KOReader plugin ships gettext catalogues (English + German). The native
// app uses a flat table like Kindle-Chess: one entry per message with an
// English and a Vietnamese text, Vietnamese being the default language.
//
// Keys are the English strings, so a missing translation falls back to a
// readable English message instead of an empty label.

#pragma once

#include <string>

namespace ksp {

enum class Language { English = 0, Vietnamese = 1 };

void setLanguage(Language language);
Language language();
const char* languageLabel(Language language);

// Returns the translation of `key` in the active language, or `key` itself
// when no entry exists.
const char* tr(const char* key);

std::string tr(const std::string& key);

// The label of a difficulty and of a technique (in the active language).
std::string difficultyLabel(const std::string& difficulty);
std::string techniqueLabel(const std::string& id);

// The messages of the engine and the game layer (the errors of a move, of a
// hint, of a failed generation) in the active language. An unknown message
// passes through unchanged.
std::string translateMessage(const std::string& message);

}  // namespace ksp
