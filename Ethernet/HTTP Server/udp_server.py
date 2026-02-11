import socket
import json
from datetime import datetime

# Cấu hình Server
UDP_IP = "0.0.0.0" # Nhận từ tất cả các card mạng
UDP_PORT = 8001

# Khởi tạo Socket UDP
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind((UDP_IP, UDP_PORT))

print(f"UDP Server đang lắng nghe tại cổng {UDP_PORT}...")

while True:
    try:
        # Tăng buffer lên 4096 để nhận đủ kể cả khi bị dính gói
        data, addr = sock.recvfrom(4096) 
        
        if not data: continue
        
        raw_str = data.decode('utf-8', errors='ignore').strip()
        
        # Xử lý trường hợp STM32 gửi nhiều gói dính liền (Extra data)
        # Tìm vị trí đóng ngoặc } cuối cùng để tránh lỗi rác phía sau
        last_brace = raw_str.rfind('}')
        if last_brace != -1:
            raw_str = raw_str[:last_brace+1]

        payload = json.loads(raw_str)
        timestamp = datetime.now().strftime('%H:%M:%S')

        rover_id = payload.get('rover_id')
        lat = payload.get('lat')
        lon = payload.get('lon')
        battery = payload.get('battery')
        modeRTK = payload.get('modeRTK')
        timeS = payload.get('timeS')
        print(f"{payload}")
        print(f"[{timestamp}] Từ {addr[0]} -> Rover {rover_id}: Lat {lat}, Lon {lon}, Battery {battery}, Mode {modeRTK}, Time {timeS}")
    except json.JSONDecodeError as je:
        print(f"Bỏ qua gói tin lỗi định dạng: {raw_str}")
    except Exception as e:
        print(f"Lỗi: {e}")
        
