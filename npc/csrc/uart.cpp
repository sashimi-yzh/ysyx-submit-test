#include "npc.h"

#include <sys/select.h>
#include <unistd.h>

namespace {

constexpr size_t UART_RX_BUFFER_SIZE = 256;

uint8_t uart_rx_buffer[UART_RX_BUFFER_SIZE];
size_t uart_rx_head = 0;
size_t uart_rx_tail = 0;

} // namespace

bool uart_rx_available() {
    if (uart_rx_head != uart_rx_tail) return true;

    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(STDIN_FILENO, &readfds);

    struct timeval timeout = {0, 0};
    if (select(STDIN_FILENO + 1, &readfds, nullptr, nullptr, &timeout) <= 0)
        return false;

    ssize_t count = read(STDIN_FILENO, uart_rx_buffer, sizeof(uart_rx_buffer));
    if (count <= 0) return false;

    uart_rx_head = 0;
    uart_rx_tail = static_cast<size_t>(count);
    return true;
}

uint32_t uart_rx_read() {
    return uart_rx_available() ? uart_rx_buffer[uart_rx_head++] : 0xffu;
}
