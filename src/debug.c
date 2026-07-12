#include "debug.h"

uint8_t debug_msg_buf[256];
Queue debug_msg;
volatile bool debug_tx_in_prog = false;

led_time_t led_times[6] = {{1000, 1000}, {100, 100}, {50, 500}, {50, 1000}, {0, 65535}, {65535, 0}}; //kind of hacky, but it's only a debug function

//there is a bug with this where bytes occassionally get corrupted
void enqueue_char(uint8_t in) {
    enqueue(&debug_msg, in);
    // If TX is idle, prime the pump — write directly into the FIFO.
    // The TX interrupt will take over from here and drain the rest.
    
    if (!DL_UART_Main_isTXFIFOFull(UART_DEBUG_INST)) {
        uint8_t b = dequeue(&debug_msg);
        DL_UART_Main_transmitData(UART_DEBUG_INST, b);
    }
    DL_UART_Main_enableInterrupt(UART_DEBUG_INST, DL_UART_MAIN_INTERRUPT_TX);
    debug_tx_in_prog = true;
}

//printf in printf.h uses this to interact with hardware
void _putchar(char character){
    while (debug_msg.size >= debug_msg.capacity); //wait for queue to empty
    enqueue_char((uint8_t)character);
}

void printstring(const char *s){
    while (*s) {
        if (*s == '\n') {
            _putchar('\r');
        }
        _putchar(*s++);
    }
}

bool debug_queue_not_empty(void) {return (debug_msg.size && debug_tx_in_prog);};

void debug_init(void){
    //probably also put serial init code here if not using SysConfig
    init_queue(&debug_msg, 256, debug_msg_buf);
    debug_puts("[diag] Debug started\n");
}

void UART_DEBUG_INST_IRQHandler(void){
    switch (DL_UART_Main_getPendingInterrupt(UART_DEBUG_INST)) {
    case DL_UART_MAIN_IIDX_TX: {
        // Drain as many bytes as the TX FIFO can accept right now.
        while (!DL_UART_Main_isTXFIFOFull(UART_DEBUG_INST)) {
            if (debug_msg.size==0) { //if queue empty
                // Queue empty — disable TX interrupt until producer re-enables it
                //DL_UART_Main_disableInterrupt(UART_DEBUG_INST, DL_UART_MAIN_INTERRUPT_TX);
                debug_tx_in_prog = false;
                break;
            }
            DL_UART_Main_transmitData(UART_DEBUG_INST, dequeue(&debug_msg));
        }
        break;
    }
    default:
        break;
    }
}

void debug_led_mode(led_state_t *led_state, enum led_mode new_mode){
    led_state->counter = 0;
    led_state->mode = new_mode;
}

//call every tick (every ms in our case to determine how to blink the LED)
void debug_led_update(led_state_t *led_state){
    //memory access isn't needed each time, but not going to optimize
    led_state->on_time = led_times[led_state->mode].on_time;
    led_state->off_time = led_times[led_state->mode].off_time;
    if (led_state->position == 0){
        if (led_state->counter >= led_state->off_time){
            led_state->counter = 0;
            led_state->position = 1;
            DL_GPIO_setPins(GPIOA, GPIO_DEBUG_LED_PIN);
        }
    } else if (led_state->position == 1){
        if (led_state->counter >= led_state->on_time){
            led_state->counter = 0;
            led_state->position = 0;
            DL_GPIO_clearPins(GPIOA, GPIO_DEBUG_LED_PIN);
        }
    }
    led_state->counter++;
}