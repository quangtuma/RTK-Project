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
        # Nhận dữ liệu (buffer size 1024 bytes)
        data, addr = sock.recvfrom(1024)
        
        # Giải mã JSON
        payload = json.loads(data.decode('utf-8'))
        timestamp = datetime.now().strftime('%H:%M:%S')

        rover_id = payload.get('rover_id')
        lat = payload.get('lat')
        lon = payload.get('lon')
        battery = payload.get('battery')
        modeRTK = payload.get('modeRTK')
        timeS = payload.get('timeS')
        print(f"{payload}")
        print(f"[{timestamp}] Từ {addr[0]} -> Rover {rover_id}: Lat {lat}, Lon {lon}, Battery {battery}, Mode {modeRTK}, Time {timeS}")

    except Exception as e:
        print(f"Lỗi: {e}")
