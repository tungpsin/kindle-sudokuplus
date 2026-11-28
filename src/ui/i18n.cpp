#include "ui/i18n.h"

namespace ksp {
namespace {

struct TranslationEntry {
    const char* key;
    const char* english;
    const char* vietnamese;
};

const TranslationEntry kTranslations[] = {
    // The application.
    {"Sudoku+", "Sudoku+", "Sudoku+"},
    {"KindleSudokuPlus", "KindleSudokuPlus", "KindleSudokuPlus"},
    {"New game", "New game", "Ván mới"},
    {"Continue", "Continue", "Tiếp tục"},
    {"Statistics", "Statistics", "Thống kê"},
    {"Played games", "Played games", "Ván đã chơi"},
    {"No games yet", "No games yet", "Chưa có ván nào"},
    {"Previous page", "Previous page", "Trang trước"},
    {"Next page", "Next page", "Trang sau"},
    {"mistakes", "mistakes", "lỗi"},
    {"Help", "Help", "Trợ giúp"},
    {"Language", "Language", "Ngôn ngữ"},
    {"Settings", "Settings", "Cài đặt"},
    {"Exit", "Exit", "Thoát"},
    {"Cancel", "Cancel", "Huỷ"},
    {"Confirm", "Confirm", "Đồng ý"},
    {"Loading", "Loading...", "Đang tải..."},
    {"Touch to start", "Touch to start", "Chạm để bắt đầu"},
    {"No saved game", "No saved game", "Chưa có ván đã lưu"},
    {"No mistakes", "No mistakes", "Không có ô sai"},
    {"Empty cells", "Empty cells", "Ô trống"},
    {"Some entries are wrong", "Some entries are wrong", "Có ô đặt sai"},
    {"This digit is already in the row, the column or the box.",
     "This digit is already in the row, the column or the box.",
     "Số này đã có trong hàng, cột hoặc ô vuông."},
    {"No hint available", "No hint available", "Không có gợi ý"},
    {"Generating...", "Generating...", "Đang tạo ván..."},
    {"Solved!", "Solved!", "Đã giải xong!"},
    {"Exit the app?", "Exit the app?", "Thoát ứng dụng?"},

    // The tool row.
    {"Undo", "Undo", "Hoàn tác"},
    {"Redo", "Redo", "Làm lại"},
    {"Notes", "Notes", "Ghi chú"},
    {"Notes: on", "Notes: on", "Ghi chú: bật"},
    {"Erase", "Erase", "Xóa"},
    {"Erase: on", "Erase: on", "Xóa: bật"},
    {"Hints", "Hints", "Gợi ý"},
    {"on", "on", "bật"},
    {"off", "off", "tắt"},
    {"Check", "Check", "Kiểm tra"},
    {"Hint", "Hint", "Gợi ý"},
    {"Menu", "Menu", "Menu"},

    // The difficulties.
    {"Beginner", "Beginner", "Sơ cấp"},
    {"Easy", "Easy", "Dễ"},
    {"Medium", "Medium", "Trung bình"},
    {"Hard", "Hard", "Khó"},
    {"Master", "Master", "Cao"},
    {"Expert", "Expert", "Chuyên gia"},
    {"Custom difficulty", "Custom difficulty", "Độ khó tùy chọn"},
    {"Difficulty", "Difficulty", "Độ khó"},

    // The statistics screen.
    {"Games played", "Games played", "Số ván đã chơi"},
    {"Finished", "Finished", "Đã hoàn thành"},
    {"Given up", "Given up", "Đã bỏ dở"},
    {"Best streak", "Best streak", "Chuỗi tốt nhất"},
    {"Average time", "Average time", "Thời gian trung bình"},
    {"Average mistakes", "Average mistakes", "Sai trung bình"},
    {"Touch to go back", "Touch to go back", "Chạm để quay lại"},

    // The help screen.
    {"Tap a digit, then tap a cell.", "Tap a digit, then tap a cell.", "Chạm một số, rồi chạm một ô."},
    {"Tap the same digit again to clear the cell.", "Tap the same digit again to clear the cell.",
     "Bấm lại đúng số đang chọn để xoá ô."},
    {"Notes switches values and marks.", "Notes switches values and marks.", "Nút ghi chú đổi giữa số và dấu."},
    {"Check marks the wrong entries.", "Check marks the wrong entries.", "Nút kiểm tra đánh dấu ô sai."},
    {"Hint shows the next technique.", "Hint shows the next technique.", "Nút gợi ý cho bước suy luận kế."},
    {"Tap anywhere to go back.", "Tap anywhere to go back.", "Chạm vào bất kỳ để quay lại."},

    // The messages of the engine and the game layer.
    {"Cannot modify a given cell.", "Cannot modify a given cell.", "Không thể sửa ô đã có số sẵn."},
    {"Cannot edit notes on a filled cell.", "Cannot edit notes on a filled cell.", "Không thể sửa ghi chú trên ô đã có số."},
    {"Digit already present in the same row, column, or box.", "Digit already present in the same row, column, or box.", "Số đã có sẵn trong cùng hàng, cột hoặc ô vuông."},
    {"The board has conflicts. Fix them before asking for a hint.", "The board has conflicts. Fix them before asking for a hint.", "Bàn có xung đột. Hãy sửa trước khi xin gợi ý."},
    {"The board does not match the solution. Fix mistakes first.", "The board does not match the solution. Fix mistakes first.", "Bàn không khớp với đáp án. Hãy sửa các lỗi trước."},
    {"The board has changed since this hint was generated.", "The board has changed since this hint was generated.", "Bàn đã thay đổi kể từ khi gợi ý này được tạo."},
    {"Candidate is already absent.", "Candidate is already absent.", "Ứng viên đã bị loại trước đó."},
    {"Nothing to undo.", "Nothing to undo.", "Không có gì để hoàn tác."},
    {"Nothing to redo.", "Nothing to redo.", "Không có gì để làm lại."},
    {"The game is finished.", "The game is finished.", "Ván đã kết thúc."},
    {"The game is already finished.", "The game is already finished.", "Ván đã kết thúc rồi."},
    {"The board is not solved.", "The board is not solved.", "Bàn chưa được giải."},
    {"Could not generate a game with the chosen difficulty. Try again.", "Could not generate a game with the chosen difficulty. Try again.", "Không tạo được ván với độ khó đã chọn. Hãy thử lại."},

    // The techniques.
    {"Naked Single", "Naked Single", "Số đơn"},
    {"Hidden Single", "Hidden Single", "Số ẩn đơn"},
    {"Locked Candidates", "Locked Candidates", "Ứng viên bị khóa"},
    {"Naked Pair", "Naked Pair", "Cặp trần"},
    {"Hidden Pair", "Hidden Pair", "Cặp ẩn"},
    {"Naked Triple", "Naked Triple", "Bộ ba trần"},
    {"Hidden Triple", "Hidden Triple", "Bộ ba ẩn"},
    {"Naked Quad", "Naked Quad", "Bộ bốn trần"},
    {"Hidden Quad", "Hidden Quad", "Bộ bốn ẩn"},
    {"X-Wing", "X-Wing", "X-Wing"},
    {"Swordfish", "Swordfish", "Swordfish"},
    {"Jellyfish", "Jellyfish", "Jellyfish"},
    {"Skyscraper", "Skyscraper", "Skyscraper"},
    {"W-Wing", "W-Wing", "W-Wing"},
    {"XY-Wing", "XY-Wing", "XY-Wing"},
    {"XYZ-Wing", "XYZ-Wing", "XYZ-Wing"},
    {"X-Chain", "X-Chain", "Chuỗi X"},
    {"XY-Chain", "XY-Chain", "Chuỗi XY"},
    {"Alternating Inference Chain", "Alternating Inference Chain", "Chuỗi suy luận xen kẽ"},
};

Language g_language = Language::English;

}  // namespace

void setLanguage(Language language) { g_language = language; }

Language language() { return g_language; }

const char* languageLabel(Language language) {
    switch (language) {
        case Language::English:
            return "English";
        case Language::Vietnamese:
            return "Tiếng Việt";
    }
    return "English";
}

const char* tr(const char* key) {
    if (key == nullptr) {
        return "";
    }
    for (const TranslationEntry& entry : kTranslations) {
        if (std::string(entry.key) == key) {
            switch (g_language) {
                case Language::English:
                    return entry.english;
                case Language::Vietnamese:
                    return entry.vietnamese;
            }
        }
    }
    return key;
}

std::string tr(const std::string& key) { return tr(key.c_str()); }


std::string translateMessage(const std::string& message) {
    if (message.empty()) {
        return message;
    }

    // The exact keys of the engine and the game layer.
    if (message == "cannot modify a given cell") {
        return tr("Cannot modify a given cell.");
    }
    if (message == "cannot edit notes on a filled cell") {
        return tr("Cannot edit notes on a filled cell.");
    }
    if (message == "digit already present in the same row, column or box") {
        return tr("Digit already present in the same row, column, or box.");
    }
    if (message == "board has conflicts") {
        return tr("The board has conflicts. Fix them before asking for a hint.");
    }
    if (message == "board does not match the solution") {
        return tr("The board does not match the solution. Fix mistakes first.");
    }
    if (message == "action is stale") {
        return tr("The board has changed since this hint was generated.");
    }
    if (message == "candidate is already absent") {
        return tr("Candidate is already absent.");
    }
    if (message == "nothing to undo") {
        return tr("Nothing to undo.");
    }
    if (message == "nothing to redo") {
        return tr("Nothing to redo.");
    }
    if (message == "game is finished") {
        return tr("The game is finished.");
    }
    if (message == "game is already finished") {
        return tr("The game is already finished.");
    }
    if (message == "board is not solved") {
        return tr("The board is not solved.");
    }
    if (message.rfind("failed to generate", 0) == 0) {
        return tr("Could not generate a game with the chosen difficulty. Try again.");
    }
    return message;
}

std::string difficultyLabel(const std::string& difficulty) {
    if (difficulty == "beginner") {
        return tr("Beginner");
    }
    if (difficulty == "easy") {
        return tr("Easy");
    }
    if (difficulty == "medium") {
        return tr("Medium");
    }
    if (difficulty == "hard") {
        return tr("Hard");
    }
    if (difficulty == "master") {
        return tr("Master");
    }
    if (difficulty == "expert") {
        return tr("Expert");
    }
    return tr("Custom");
}

std::string techniqueLabel(const std::string& id) {
    if (id == "naked_singles") {
        return tr("Naked Single");
    }
    if (id == "hidden_singles") {
        return tr("Hidden Single");
    }
    if (id == "locked_candidates") {
        return tr("Locked Candidates");
    }
    if (id == "naked_pairs") {
        return tr("Naked Pair");
    }
    if (id == "hidden_pairs") {
        return tr("Hidden Pair");
    }
    if (id == "naked_triples") {
        return tr("Naked Triple");
    }
    if (id == "hidden_triples") {
        return tr("Hidden Triple");
    }
    if (id == "x_wing") {
        return tr("X-Wing");
    }
    if (id == "swordfish") {
        return tr("Swordfish");
    }
    if (id == "jellyfish") {
        return tr("Jellyfish");
    }
    if (id == "skyscraper") {
        return tr("Skyscraper");
    }
    if (id == "xy_wing") {
        return tr("XY-Wing");
    }
    if (id == "xyz_wing") {
        return tr("XYZ-Wing");
    }
    if (id == "w_wing") {
        return tr("W-Wing");
    }
    if (id == "naked_quads") {
        return tr("Naked Quad");
    }
    if (id == "x_chain") {
        return tr("X-Chain");
    }
    if (id == "xy_chain") {
        return tr("XY-Chain");
    }
    if (id == "hidden_quads") {
        return tr("Hidden Quad");
    }
    if (id == "aic") {
        return tr("Alternating Inference Chain");
    }
    return id;
}

}  // namespace ksp
