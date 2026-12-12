# AutoDeco AI (Geode Mod for Geometry Dash 2.2081)

Mod **AutoDeco AI** giúp tự động trang trí (Auto-Deco) layout trong Geometry Dash Level Editor cho **Android** và **PC (Windows)** bằng cơ chế **Hybrid AI**: kết hợp thuật toán phân tích cấu trúc cục bộ (nhanh, chạy offline) và tùy chọn gọi **Cloud AI API (Gemini / OpenAI / Custom)** để phối màu và đặt chi tiết nghệ thuật theo prompt!

---

## Tính năng chính

- **8 phong cách trang trí (Styles):**
  1. **Modern Clean**: Khối phẳng sắc nét, viền 2 màu, độ bóng nhẹ.
  2. **Neon Glow**: Khối tối tương phản mạnh, viền phát sáng, blending glow & pulse trigger.
  3. **Cyber Tech**: Lưới mạch điện tử, góc nhấn, bánh răng/saw nền.
  4. **Core / Overdetail**: Chi tiết dày đặc nhiều lớp, bánh răng cơ khí & hạt sáng.
  5. **Synthwave / Retro**: Tông hoàng hôn tím hồng – vàng cam kiểu thập niên 80.
  6. **Crystal / Nature**: Tông ngọc lục bảo phát quang mềm mại.
  7. **Minimal Mono**: Tối giản trắng đen + 1 màu nhấn tinh tế.
  8. **Hell / Crimson**: Đỏ thẫm rực lửa, hào quang ác quỷ & pulse mạnh.
- **Phân tích cấu trúc thông minh (`LayoutAnalyzer`)**:
  - Tự nhận diện cạnh ngoài (`top / bottom / left / right`) so với phần lõi bên trong của các cụm block ghép liền nhau.
  - Tự động đặt viền đúng cạnh ngoài, hoa văn vào lõi trong, hào quang sau gai/cổng/orb, và sao/ánh sáng/bánh răng ở khoảng không an toàn (`B3–B5`).
  - Hỗ trợ **Selected Only** (chỉ deco vùng đang chọn) hoặc **Full Level**.
- **Cloud AI Hybrid (`Gemini` / `OpenAI` / `Custom`)**:
  - Nhập API Key và prompt tự do (ví dụ: `"neon blue & pink cyberpunk with lots of stars"`) ngay trong popup trong Editor!
  - Nếu mất mạng hoặc lỗi API, mod tự động fallback về bộ sinh cục bộ để không bị gián đoạn.
- **Hỗ trợ Undo 1 chạm & Auto Color/Pulse Triggers**:
  - Toàn bộ object sinh ra được gộp thành **1 thao tác Undo duy nhất** (`Ctrl+Z` hoặc nút Undo).
  - Dùng riêng kênh màu `20–24` để không đè lên kênh màu gốc của bạn.

---

## Cách build file `.geode` cho Android (Khuyên dùng: GitHub Actions)

Vì thiết bị Android không cài sẵn Android NDK + Geode SDK, cách nhanh và sạch nhất là build tự động trên GitHub:

1. Đẩy thư mục `AutoDecoAI` lên một repository GitHub của bạn (nhánh `main` hoặc `master`).
2. Workflow có sẵn trong `.github/workflows/build.yml` (dùng `geode-sdk/build-geode-mod@main`) sẽ tự động chạy và build ra 3 bản:
   - **`Android64`** (khuyên dùng cho hầu hết điện thoại Android hiện đại)
   - **`Android32`**
   - **`Win64`**
3. Vào tab **Actions** trên GitHub -> chọn workflow run mới nhất -> tải **Artifacts** (`autodeco-ai-Android64`).
4. Giải nén lấy file `.geode`, mở **Geode Launcher trên Android** -> **Mods** -> **Install from File** (hoặc copy vào thư mục `geode/mods/`).

---

## Build cục bộ (Nếu máy tính/môi trường có Geode CLI & Android NDK)

```bash
export GEODE_SDK=/path/to/geode-sdk
cmake -B build -G Ninja -DGEODE_TARGET_PLATFORM=Android64
cmake --build build
```

---

## Kiến trúc mã nguồn

- `src/main.cpp` — Hook `EditorUI::init` gắn nút **AI Deco** vào thanh công cụ Editor (`undo-menu` / `settings-menu`).
- `src/deco/StylePresets.*` — Định nghĩa 8 phong cách màu sắc, độ phát sáng, tần suất chi tiết.
- `src/deco/ObjectCatalog.*` — Quét động `ObjectToolbox::sharedState()->m_allKeys` ở runtime để chọn ID object thật trong GD 2.2081 & serialize object string.
- `src/deco/LayoutAnalyzer.*` — Phân tích lưới 30x30, cạnh hở, cụm platform, gai, cổng và tóm tắt JSON cho AI.
- `src/deco/AutoDecoEngine.*` — Bộ tổng hợp deco đa lớp + Color/Pulse trigger + UndoObject.
- `src/ai/AIClient.*` — Gọi async API (Gemini / OpenAI / Custom) bằng `geode::utils::web` & `geode::async::TaskHolder`.
- `src/ui/AutoDecoPopup.*` — Giao diện chọn style, bật/tắt tùy chọn, nhập prompt và cấu hình API ngay trong Editor.
