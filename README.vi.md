# KindleSudokuPlus

[English](README.md) | **Tiếng Việt**

Ứng dụng Sudoku gốc (native) cho máy Kindle đã bẻ khoá, được chuyển thể từ
plugin KOReader [Sudoku+](https://github.com/bvonloesch/sudokuplus.koplugin).

![Bàn cờ trong lúc chơi](doc/screenshots/vi/game.png)

Ứng dụng là một file nhị phân C++17/GTK2 duy nhất: không cần runtime Lua,
không cần tài nguyên kèm theo và không cần mạng. Engine, các mức độ khó, hệ
thống gợi ý và phần trạng thái của định dạng lưu đều được viết lại từ plugin,
và file lưu do plugin tạo ra vẫn mở tiếp được trong ứng dụng.

## Tính năng

- Sáu mức độ khó (beginner, easy, medium, hard, master, expert).
- Mười bảy kỹ thuật giải Sudoku của con người, dùng cho cả chấm độ khó và hệ
  thống gợi ý.
- Gợi ý nêu tên kỹ thuật và khoanh vùng các ô thuộc mẫu kỹ thuật đó.
- Hai cách chơi, chuyển trong menu: hiện sẵn số gợi ý của mọi ô trống, hoặc
  bàn sạch để bạn tự ghi số nháp.
- Hoàn tác/làm lại luôn đúng một nước, nút kiểm tra đánh dấu các ô sai, cảnh
  báo ngay khi số vừa điền trùng với bàn cờ, và đồng hồ chơi.
- Chế độ Xóa: bật lên thì mọi ô được chạm đều bị xoá.
- Ván đã chơi: các ván đã hoàn thành gần nhất, phân trang, mỗi ván có bàn cờ,
  thời gian, số lỗi và số gợi ý.
- Thống kê: số ván chơi, tỉ lệ thắng, chuỗi thắng, số lỗi trung bình và các
  kỹ thuật bạn dùng nhiều nhất.
- Tiếng Anh và Tiếng Việt, chuyển được trong menu.
- Số của đề bài được vẽ bằng màu xám riêng và không đậm, tách bạch với các số
  đen đậm mà bạn điền — và mọi tông màu trên bàn đều nằm ở các bậc xám tối
  của màn hình e-ink, nơi các mức xám giữa bị dither thành nhiễu hạt.

## Ảnh chụp màn hình

Tiếng Việt:

| Menu | Chọn độ khó | Thống kê | Ván đã chơi |
| --- | --- | --- | --- |
| ![Menu](doc/screenshots/vi/launcher.png) | ![Chọn độ khó](doc/screenshots/vi/difficulty.png) | ![Thống kê](doc/screenshots/vi/stats.png) | ![Ván đã chơi](doc/screenshots/vi/games.png) |

| Bàn cờ | Trợ giúp |
| --- | --- |
| ![Bàn cờ](doc/screenshots/vi/game.png) | ![Trợ giúp](doc/screenshots/vi/help.png) |

English:

| Launcher | Difficulty | Statistics | Played games |
| --- | --- | --- | --- |
| ![Launcher](doc/screenshots/en/launcher.png) | ![Difficulty](doc/screenshots/en/difficulty.png) | ![Statistics](doc/screenshots/en/stats.png) | ![Played games](doc/screenshots/en/games.png) |

| Board | Help |
| --- | --- |
| ![Board](doc/screenshots/en/game.png) | ![Help](doc/screenshots/en/help.png) |

*Tất cả ảnh chụp màn hình đều do ứng dụng tự vẽ
(`kindlesudokuplus --lang vi --render <file> <screen>`), ở độ phân giải của
máy Kindle Paperwhite (1072x1448).*

## Cài đặt

Các gói cài sẵn được đính kèm theo từng
[bản phát hành](../../releases): chép file `kindlesudokuplus` vào một thư mục
trên Kindle và khởi động qua launcher của máy (KUAL), hoặc giải nén
`kindlesudokuplus-documents.zip` vào thư mục `documents` rồi chạy
`sh start.sh`.

## Dữ liệu

| File | Ý nghĩa |
| --- | --- |
| `kindlesudokuplus.sdr/data/save.json` | Trạng thái ván đang chơi (JSON v3 của plugin, không chứa lịch sử nước đi) |
| `kindlesudokuplus.sdr/data/undo.json` | 10 nước đã đi gần nhất của ván đang chơi, để hoàn tác sau khi mở lại ứng dụng |
| `kindlesudokuplus.sdr/data/stats.json` | Nhật ký ván chơi và thống kê |
| `kindlesudokuplus.sdr/data/settings.txt` | Cài đặt |

Các khoá trạng thái của file save theo đúng JSON version 3 của plugin, nên
ván lưu bởi plugin vẫn chơi tiếp được trong ứng dụng (ứng dụng giữ lịch sử
nước đi trong `undo.json` thay vì trong file save, để file save luôn nhỏ dù
ván chơi kéo dài bao lâu).

## Điều khiển

Ứng dụng chỉ dùng cảm ứng.

| Thao tác | Kết quả |
| --- | --- |
| Chạm ô trống | Chọn ô (các số ở thanh số sẽ điền vào ô đang chọn) |
| Chạm số ở thanh số | Chọn số; chạm ô để điền số đó vào ô |
| Chạm lại đúng số đó vào cùng ô | Xoá ô (engine trả lại các candidate đã loại trước đó) |
| Ghi chú | Bật/tắt chế độ ghi số nháp (không dùng được khi gợi ý đang bật) |
| Xóa | Bật/tắt chế độ xoá: mọi ô được chạm sẽ bị xoá |
| Kiểm tra | Đánh dấu các ô sai trên bàn |
| Gợi ý | Nêu tên kỹ thuật và khoanh vùng các ô liên quan |
| Menu | Về menu chính (đồng hồ chơi tạm dừng) |

Mục "Gợi ý: bật/tắt" trong menu chuyển giữa hai cách chơi: khi bật, bàn hiển
thị mọi số gợi ý của từng ô trống và số nháp thủ công được ẩn; khi tắt, bàn
chỉ hiển thị số nháp bạn tự ghi bằng nút Ghi chú. Lựa chọn được ghi nhớ.

## Build

Xem [BUILD.md](BUILD.md) cho quy trình build đã kiểm chứng (Docker, cross
build cho armv7, đóng gói).

Để thử ứng dụng mà không có máy thật, trình giả lập Kindle chạy ứng dụng trên
màn hình ảo và hiển thị trong trình duyệt (tự co giãn vừa cửa sổ):

```sh
scripts/kindle-sim.sh    # rồi mở http://localhost:7900/vnc.html?resize=scale&autoconnect=true
scripts/kindle-sim.sh --stop
```

```sh
scripts/build.sh              # build native, test và oracle so sánh
scripts/build.sh --kindlehf   # cross build cho Kindle (armv7)
scripts/build.sh --all        # cả hai, kèm các gói trong dist/
scripts/build.sh --docker     # tương tự, bên trong container build
```

Các bước build native riêng lẻ:

```sh
meson setup builddir_native && meson compile -C builddir_native
meson test -C builddir_native          # unit test
sh scripts/parity.sh builddir_native/kindlesudokuplus   # oracle so sánh (parity)
```

Oracle so sánh chạy phần Lua của plugin và bản port native trên cùng các
trường hợp, rồi so kết quả từng byte — mọi khác biệt giữa bản port và bản gốc
hiện lên ngay như một diff thất bại.

## Cấu trúc mã nguồn

```
src/engine/   logic thuần: board, masks, candidates, solver, techniques,
              generator, hints (không GTK, không biến toàn cục)
src/game/     trạng thái ván chơi, định dạng lưu, thống kê, bộ mã hoá JSON
src/storage/  đường dẫn, cài đặt, file IO
src/ui/       layout, vẽ bàn cờ, các màn hình, bản dịch
tests/ctest/  unit test (meson test)
tests/reference/  phần Lua của plugin, dùng làm oracle so sánh
doc/screenshots/  các ảnh chụp màn hình của file này
```

## Ghi nhận (Credits)

- [Sudoku+](https://github.com/bvonloesch/sudokuplus.koplugin) của Boris von
  Loesch và cộng đồng Sudoku+ — gameplay, các mức độ khó, bộ kỹ thuật, hệ
  thống gợi ý và định dạng lưu mà ứng dụng này chuyển thể (AGPL-3.0). Phần
  Lua của plugin được kèm trong `tests/reference/lua` và dùng làm oracle so
  sánh (parity) trong lúc phát triển.
- [rustoku](THIRD_PARTY_NOTICES) của Samuel Huang — cơ sở thuật toán của
  solver, các kỹ thuật giải và bộ sinh đề (MIT).
- [HoDoKu](THIRD_PARTY_NOTICES) của Bernhard Hobiger — dữ liệu điểm kỹ thuật
  (GPL-3.0).
- [koxtoolchain](https://github.com/koreader/koxtoolchain) và
  [KOReader](https://github.com/koreader/koreader) — bộ công cụ cross build
  cho Kindle và nền tảng mà ứng dụng xây dựng trên đó.

## Giấy phép

AGPL-3.0-only, xem [LICENSE](LICENSE) và
[THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES).
