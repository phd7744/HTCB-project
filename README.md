# Hệ Thống Giám Sát Bãi Đỗ Xe Thông Minh (Smart Parking System)

Dự án này là một hệ thống giám sát trạng thái bãi đỗ xe thông minh sử dụng vi điều khiển **ESP32**, cảm biến ánh sáng **LDR**, giao thức truyền thông không dây **ESP-NOW**, cùng với một hệ thống **Backend Node.js/Express** kết nối cơ sở dữ liệu **MongoDB** để ghi lại lịch sử trạng thái đỗ xe.

---

## 1. Giới thiệu tổng quan về dự án

Hệ thống được thiết kế để theo dõi tình trạng trống/có xe của các vị trí đỗ xe (Parking Slots) theo thời gian thực. 

### Các tính năng chính:
- **Phát hiện xe đỗ thông minh**: Mỗi ô đỗ xe sử dụng 3 cảm biến quang trở (LDR) để đo độ sáng. Việc kết hợp 3 cảm biến giúp tránh các trường hợp báo sai (ví dụ: bóng người đi qua, góc khuất ánh sáng nhỏ). Chỉ khi tất cả 3 cảm biến đều bị che khuất thì hệ thống mới xác định là có xe đỗ.
- **Giải pháp phần cứng linh hoạt**:
  - **Node 1 (Sử dụng ADS1115)**: Đọc giá trị cảm biến thông qua bộ chuyển đổi ADC 16-bit ngoài (ADS1115) qua giao tiếp I2C, mang lại độ phân giải cao và giảm tải cho ADC nội của ESP32.
  - **Node 2 (Không sử dụng ADS1115)**: Đọc trực tiếp cảm biến bằng các chân ADC nội có sẵn trên ESP32 để tối ưu hóa chi phí phần cứng.
- **Mạng truyền thông không dây ESP-NOW**: Các cảm biến gửi trạng thái đỗ xe tới thiết bị điều khiển trung tâm (ESP32 Master) thông qua giao thức ESP-NOW (tốc độ cao, không cần kết nối Wi-Fi Router, tiết kiệm năng lượng).
- **Bộ chuyển đổi HTTP Gateway**: ESP32 Master sau khi nhận dữ liệu từ các Node cảm biến sẽ chuyển đổi và gửi dữ liệu lên Backend Server bằng kết nối Wi-Fi thông qua giao thức HTTP POST.
- **Quản lý dữ liệu tập trung**: Backend Server nhận dữ liệu và lưu trữ lịch sử thay đổi vào cơ sở dữ liệu MongoDB phục vụ cho việc thống kê, quản lý và hiển thị thông tin.

---

## 2. Cấu trúc thư mục dự án

```text
HTCB/
├── .pio/                         # Thư mục build tạm thời của PlatformIO
├── .vscode/                      # Cấu hình VS Code cho PlatformIO
├── backend/                      # Mã nguồn Backend Server (Node.js)
│   ├── node_modules/             # Các thư viện phụ thuộc của Node.js
│   ├── package.json              # Khai báo thư viện và script của NodeJS (Express, Mongoose...)
│   ├── package-lock.json         # Lockfile chi tiết các phiên bản thư viện
│   └── server.js                 # File chạy chính của server Express & kết nối MongoDB
├── include/                      # Thư mục chứa các file header (.h) dùng chung
│   └── README
├── lib/                          # Thư mục chứa các thư viện tự định nghĩa (nếu có)
├── src/                          # Mã nguồn Firmware cho ESP32 (C++/Arduino)
│   ├── ads115.cpp                # Firmware cho Node 1 (Đọc 3 cảm biến qua ADS1115 + ESP-NOW)
│   ├── main.cpp                  # Firmware cho ESP32 Master (Nhận ESP-NOW + Gửi HTTP POST lên Server)
│   └── nonads115.cpp             # Firmware cho Node 2 (Đọc trực tiếp LDR qua chân ADC nội + ESP-NOW)
├── test/                         # Thư mục chứa các file test của PlatformIO
├── platformio.ini                # File cấu hình PlatformIO (chứa thông tin build các môi trường khác nhau)
└── README.md                     # Tài liệu tổng quan hệ thống (File này)
```

### Chi tiết các môi trường cấu hình trong [platformio.ini](file:///e:/esp32_course/HTCB_Project/HTCB/platformio.ini):
PlatformIO được thiết lập chia làm 3 môi trường biên dịch tương ứng với 3 mạch ESP32 trong hệ thống:
1. `env:master`: Biên dịch file [main.cpp](file:///e:/esp32_course/HTCB_Project/HTCB/src/main.cpp). Loại trừ `ads115.cpp` và `nonads115.cpp`.
2. `env:ads1115`: Biên dịch file [ads115.cpp](file:///e:/esp32_course/HTCB_Project/HTCB/src/ads115.cpp) và thêm thư viện hỗ trợ `adafruit/Adafruit ADS1X15`. Loại trừ `main.cpp` và `nonads115.cpp`.
3. `env:nonads1115`: Biên dịch file [nonads115.cpp](file:///e:/esp32_course/HTCB_Project/HTCB/src/nonads115.cpp). Loại trừ `main.cpp` và `ads115.cpp`.

---

## 3. Nguyên lý hoạt động và Xử lý logic của hệ thống

Sơ đồ hoạt động luồng dữ liệu của hệ thống:
```mermaid
graph TD
    subgraph "Tầng Cảm Biến (Sensor Nodes)"
        A1[3x LDRs] -->|I2C| B1[ADS1115 - Node 1]
        A2[3x LDRs] -->|Analog| B2[ESP32 ADC Nội - Node 2]
    end

    subgraph "Mạng Nội Bộ"
        B1 -->|ESP-NOW Ch.13| C[ESP32 Master]
        B2 -->|ESP-NOW Ch.13| C
    end

    subgraph "Tầng Máy Chủ (Backend Server & Database)"
        C -->|Wi-Fi HTTP POST| D[Node.js Express Server]
        D -->|Mongoose| E[(MongoDB Database)]
    end
```

### 3.1. Logic xử lý tại các Node Cảm biến (Node 1 và Node 2)
1. **Thu thập dữ liệu**:
   - **Node 1**: Truy vấn dữ liệu từ bộ chuyển đổi ADS1115 qua I2C (các kênh A0, A2, A3).
   - **Node 2**: Đọc trực tiếp các cổng Analog nội trên ESP32 (GPIO 34, 32, 35).
2. **Logic kiểm tra trạng thái xe đỗ (Debounce & State Machine)**:
   - Các giá trị quang trở LDR được so sánh với ngưỡng định trước (`THRESHOLD` ứng với từng chân cảm biến). Khi có vật chắn (xe đỗ lên trên), cường độ ánh sáng giảm làm cho giá trị LDR tụt xuống thấp hơn ngưỡng chắn (`blocked = true`).
   - **Xe đi vào đỗ**: Chỉ khi **cả 3 cảm biến đều bị che** (`allBlocked = true`) duy trì liên tục trong **2000ms (2 giây)**, trạng thái ô đỗ mới cập nhật thành "Đang đỗ xe" (`occupied = true`). Trong lúc chờ 2 giây này (trạng thái chuyển tiếp), đèn LED báo hiệu (GPIO 25) sẽ sáng lên.
   - **Xe rời bãi**: Chỉ khi **cả 3 cảm biến đều sáng trở lại** (`allClear = true`) duy trì liên tục trong **2000ms (2 giây)**, ô đỗ mới cập nhật thành "Trống" (`occupied = false`). Đèn LED báo hiệu cũng sáng lên trong thời gian chuyển tiếp này.
   - Cơ chế trễ 2 giây (debounce) giúp loại bỏ nhiễu động từ môi trường ngoài như mây trôi, bóng người đi qua, hoặc đèn xe nhấp nháy tạm thời.
3. **Truyền dẫn không dây qua ESP-NOW**:
   - Khi trạng thái thay đổi (`occupied != lastSentState`), Node cảm biến gửi gói tin chứa Struct dữ liệu:
     ```cpp
     struct ParkingData {
         int nodeId;      // Node 1 hoặc Node 2
         bool occupied;   // Trạng thái đỗ xe (true/false)
     };
     ```
   - Node sẽ gửi tới địa chỉ MAC của ESP32 Master trên **kênh Wi-Fi 13**.
   - **Chống va chạm (Collision Avoidance)**: Trước khi gửi, hệ thống gọi hàm delay ngẫu nhiên dạng lệch pha giữa các Node (`50 + random(10, 100)` ms cho Node 1 và `100 + random(10, 100)` ms cho Node 2) nhằm giảm tỷ lệ xung đột tín hiệu khi phát sóng cùng lúc.
   - **Cơ chế xác thực (ACK & Retry)**: Nếu gửi thất bại hoặc chưa nhận được phản hồi xác thực (`awaitingAck = true`), hệ thống sẽ gửi lại sau mỗi 2 giây cho đến khi nhận được xác thực thành công.

### 3.2. Logic xử lý tại ESP32 Master
1. **Thiết lập kết nối song song**:
   - Khởi động chế độ Wi-Fi Station để kết nối Internet vào mạng nội bộ (Wi-Fi `"NhaCuaBoi"`).
   - Đồng thời khởi tạo dịch vụ ESP-NOW, lắng nghe dữ liệu từ các Node cảm biến thông qua cơ chế callback (`onDataRecv`).
2. **Xử lý sự kiện**:
   - Khi nhận được dữ liệu qua ESP-NOW, callback sẽ phân loại gói tin dựa trên `nodeId` (Node 1 tương ứng ô đỗ A1, Node 2 tương ứng ô đỗ A2).
   - Nếu phát hiện có sự thay đổi trạng thái so với dữ liệu lưu trữ tạm thời tại Master, hệ thống lập tức bật cờ báo hiệu (`pendingSend = true`).
3. **Đóng vai trò Gateway gửi dữ liệu lên HTTP Server**:
   - Tại hàm `loop()`, nếu cờ `pendingSend` được kích hoạt, ESP32 Master sẽ đóng gói dữ liệu dạng JSON:
     ```json
     {
       "slotId": "A1",
       "nodeId": 1,
       "occupied": true
     }
     ```
   - Thực hiện yêu cầu HTTP POST gửi chuỗi JSON này đến Endpoint: `http://192.168.1.6:3000/parking`.
   - In trạng thái giám sát trực quan ra màn hình Serial Monitor.

### 3.3. Xử lý tại Backend (Node.js & MongoDB)
1. **Lưu trữ lịch sử (Logging)**:
   - Khi endpoint `POST /parking` được gọi, server nhận dữ liệu JSON từ ESP32 Master.
   - Đối tượng Model `Parking` (được định nghĩa qua thư viện Mongoose) sẽ lưu trữ bản ghi vào Database với định dạng:
     - `slotId` (String): ID ô đỗ (A1, A2,...)
     - `nodeId` (Number): ID thiết bị cảm biến gửi tin (1, 2)
     - `occupied` (Boolean): Trạng thái (true = có xe, false = trống)
     - `time` (Date): Thời điểm ghi nhận thay đổi (mặc định lấy thời gian thực của server).
2. **Cung cấp API truy xuất dữ liệu**:
   - Endpoint `GET /parking` truy vấn toàn bộ danh sách lịch sử đỗ xe lưu trữ trong cơ sở dữ liệu `smart_parking` để trả về dưới định dạng JSON cho ứng dụng frontend hoặc quản lý sử dụng.

---

## 4. Công nghệ và Kỹ thuật sử dụng

### Phần cứng & Firmware:
- **Vi điều khiển**: ESP32 (WROOM-32) hoạt động ở cả 2 chế độ Wi-Fi Station và ESP-NOW.
- **Cảm biến quang trở LDR**: Đo cường độ ánh sáng môi trường.
- **Bộ ADS1115**: Chuyển đổi tín hiệu tương tự sang số (ADC) 16-bit độ phân giải cao qua giao tiếp I2C.
- **Ngôn ngữ lập trình**: C++ chạy trên nền **Framework Arduino** tích hợp trong hệ sinh thái **PlatformIO**.
- **Thư viện chính**:
  - `Adafruit_ADS1X15`: Đọc bộ chuyển đổi ADC ngoài.
  - `esp_now.h` & `esp_wifi.h`: Thao tác trực tiếp với phần cứng truyền dẫn không dây độc quyền của Espressif.
  - `HTTPClient.h` & `WiFi.h`: Kết nối mạng LAN và thực hiện gửi yêu cầu web API.

### Backend & Cơ sở dữ liệu:
- **Runtime Environment**: **Node.js** (v18+).
- **Web Framework**: **Express.js** (v5.x) - Xây dựng các API Endpoint RESTful gọn nhẹ.
- **Database**: **MongoDB** (Local instance).
- **ORM/ODM**: **Mongoose** (v9.x) - Lược đồ hóa dữ liệu trên MongoDB và xử lý truy vấn bất đồng bộ.
- **Công cụ hỗ trợ**:
  - `Nodemon`: Tự động khởi động lại Server mỗi khi phát hiện thay đổi trong mã nguồn Backend.
  - `Cors`: Cấu hình chia sẻ tài nguyên nguồn gốc chéo cho phép các client frontend khác gọi API.

### Các Kỹ thuật lập trình nổi bật:
- **Debounce Logic bằng thời gian không khóa (Non-blocking Time Debounce)**: Sử dụng hàm `millis()` thay thế cho `delay()` truyền thống để vừa lọc nhiễu tín hiệu cảm biến vừa giữ chương trình hoạt động trơn tru không bị nghẽn (non-blocking).
- **Lệch pha truyền thông (Communication Jitter)**: Sử dụng khoảng delay ngẫu nhiên nhỏ trước khi gửi gói tin để phòng tránh việc hai Node cảm biến gửi đè sóng lên nhau làm lỗi gói tin.
- **Promiscuous Mode Channel Lock**: Ép kênh phát sóng Wi-Fi của các Node cảm biến và Master về cùng một kênh cố định (Kênh 13) nhằm đảm bảo tốc độ và chất lượng liên kết ESP-NOW ổn định nhất.

---

## 5. Hướng dẫn khởi chạy dự án

### Bước 1: Chuẩn bị cơ sở dữ liệu
- Đảm bảo bạn đã cài đặt và khởi động dịch vụ **MongoDB** trên máy tính cục bộ (mặc định tại cổng `27017`).

### Bước 2: Cài đặt và khởi chạy Backend Server
1. Truy cập vào thư mục `backend/`:
   ```bash
   cd backend
   ```
2. Cài đặt các thư viện cần thiết:
   ```bash
   npm install
   ```
3. Chạy server ở chế độ phát triển (sẽ tự tải lại khi sửa code):
   ```bash
   npm run dev
   ```
   *Server sẽ chạy tại địa chỉ mặc định: `http://localhost:3000`.*

### Bước 3: Nạp chương trình cho các mạch ESP32
Mở dự án bằng phần mềm **VS Code** có cài sẵn extension **PlatformIO**.
1. **Nạp cho ESP32 Master**:
   - Chọn môi trường `env:master` trên thanh trạng thái PlatformIO.
   - Nhấn **Build** và **Upload** để nạp chương trình.
2. **Nạp cho ESP32 Node 1 (Có ADS1115)**:
   - Hãy chắc chắn rằng bạn đã cập nhật địa chỉ MAC của ESP32 Master vào biến `receiverMac[]` trong file [ads115.cpp](file:///e:/esp32_course/HTCB_Project/HTCB/src/ads115.cpp).
   - Chọn môi trường `env:ads1115`.
   - Nhấn **Build** và **Upload** để nạp chương trình.
3. **Nạp cho ESP32 Node 2 (Không có ADS1115)**:
   - Tương tự, cập nhật địa chỉ MAC của ESP32 Master vào biến `receiverMac[]` trong file [nonads115.cpp](file:///e:/esp32_course/HTCB_Project/HTCB/src/nonads115.cpp).
   - Chọn môi trường `env:nonads1115`.
   - Nhấn **Build** và **Upload** để nạp chương trình.
