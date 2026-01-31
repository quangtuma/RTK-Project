#include "socket.h"
#include "wizchip_conf.h"

#define TELNET_PORT 23
uint8_t eth_buf[1024]; // Buffer nhận dữ liệu

void telnet_server_loop(void) {
    uint8_t s = 0; // Sử dụng socket số 0
    uint16_t size;

    switch(getSn_SR(s)) {
        case SOCK_CLOSED:
            socket(s, Sn_MR_TCP, TELNET_PORT, 0);
            break;

        case SOCK_INIT:
            listen(s);
            break;

        case SOCK_ESTABLISHED:
            // Có máy tính kết nối vào
            if((size = getSn_RX_RSR(s)) > 0) {
                memset(eth_buf, 0, sizeof(eth_buf));
                recv(s, eth_buf, size); // Nhận lệnh từ người dùng
                
                // Xử lý lệnh
                process_command(s, (char*)eth_buf);
            }
            break;
    }
}
