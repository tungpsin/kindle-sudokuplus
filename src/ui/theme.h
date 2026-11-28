// Drawing colours.
//
// The KOReader plugin paints with luminance-only inks so that a whole
// framebuffer inversion (night mode) keeps the contrast. The native app
// follows the same rule: every colour is a grey level between 0.0 (black)
// and 1.0 (white).
//
// KindleChess uses a light board (0.72) on a light page (0.92); the Sudoku
// app uses the same idea with darker grid lines.

#pragma once

namespace ksp {
namespace theme {

// Grey levels, matching the plugin's luminance-only palette.
constexpr double kPage = 0.92;
constexpr double kBoard = 0.97;
constexpr double kGridThin = 0.55;
constexpr double kGridThick = 0.15;
constexpr double kDigit = 0.0;
constexpr double kGiven = 0.35;          // the digits of the puzzle: a light
                                         // grey (level 5 of the 16 grey
                                         // levels, the darkest tone that
                                         // still reads faint next to the
                                         // black digits of the player)
constexpr double kNote = 0.35;           // also the colour of the status
                                         // line: a solid dark tone, since
                                         // the middle greys of an e-ink
                                         // display dither into noise
constexpr double kHighlight = 0.85;
constexpr double kSelection = 0.0;       // the armed bar button
constexpr double kSelectionText = 1.0;   // the text on the armed bar button
constexpr double kSelectionCell = 0.78;  // the selected board cell: a grey
                                         // wash, the digit stays dark
constexpr double kDisabled = 0.65;
constexpr double kWrongFill = 0.75;

}  // namespace theme
}  // namespace ksp
