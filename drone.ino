#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

// ============================================
//  전역 변수
// ============================================
volatile unsigned long system_millis = 0;

unsigned char startBit_1 = 0x26;
unsigned char startBit_2 = 0xa8;
unsigned char startBit_3 = 0x14;
unsigned char startBit_4 = 0xb1;
unsigned char len = 0x14;

int roll = 0;
int pitch = 0;
int yaw = 0;
int throttle = 0;

bool autoMode = 0;
int autoStep = 0;
unsigned long stepStartTime = 0;

// ============================================
//  millis() 대체 타이머1 인터럽트
// ============================================
ISR(TIMER1_COMPA_vect)
{
    system_millis++;
}

unsigned long millis()
{
    unsigned long m;
    cli();
    m = system_millis;
    sei();
    return m;
}

// ============================================
//  UART 초기화 (9600bps)
// ============================================
void UART0_init()
{
    UBRR0H = 0;
    UBRR0L = 103;  // 9600 baud (16 MHz)

    UCSR0A = 0x00;
    UCSR0B = (1 << TXEN0) | (1 << RXEN0);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);  // 8N1
}

void UART0_send_byte(uint8_t data)
{
    while (!(UCSR0A & (1 << UDRE0)));
    UDR0 = data;
}

// ============================================
//  드론 명령 전송
// ============================================
void sendDroneCommand()
{
    UART0_send_byte(startBit_1);
    UART0_send_byte(startBit_2);
    UART0_send_byte(startBit_3);
    UART0_send_byte(startBit_4);

    UART0_send_byte(len);

    UART0_send_byte((unsigned char)roll);
    UART0_send_byte((unsigned char)pitch);
    UART0_send_byte((unsigned char)yaw);
    UART0_send_byte((unsigned char)throttle);

    UART0_send_byte(0); // option 등 필요하면 추가
}

// ============================================
//  동작 함수들
// ============================================
void driveForward()
{
    pitch = 120;
    roll = 0;
    yaw = 0;
}

void turnLeft()
{
    yaw = -150;
    roll = 0;
    pitch = 0;
}

// ============================================
//  사각형 자동 주행
// ============================================
void runAutoSquare()
{
    unsigned long now = millis();

    switch (autoStep)
    {
        case 0: // 이륙 상승 단계
            throttle = 80;
            roll = pitch = yaw = 0;
            stepStartTime = now;
            autoStep = 1;
            break;

        case 1: // 직진 5m
            if (now - stepStartTime < 3000)
                driveForward();
            else {
                autoStep = 2;
                stepStartTime = now;
            }
            break;

        case 2: // 좌회전
            if (now - stepStartTime < 1000)
                turnLeft();
            else {
                autoStep = 3;
                stepStartTime = now;
            }
            break;

        case 3:
            if (now - stepStartTime < 3000)
                driveForward();
            else {
                autoStep = 4;
                stepStartTime = now;
            }
            break;

        case 4:
            if (now - stepStartTime < 1000)
                turnLeft();
            else {
                autoStep = 5;
                stepStartTime = now;
            }
            break;

        case 5:
            if (now - stepStartTime < 3000)
                driveForward();
            else {
                autoStep = 6;
                stepStartTime = now;
            }
            break;

        case 6:
            if (now - stepStartTime < 1000)
                turnLeft();
            else {
                autoStep = 7;
                stepStartTime = now;
            }
            break;

        case 7: // 마지막 직진 후 종료
            if (now - stepStartTime < 3000)
                driveForward();
            else {
                autoMode = 0;
                roll = pitch = yaw = throttle = 0;
            }
            break;

        default:
            autoMode = 0;
            break;
    }
}

// ============================================
//   메인
// ============================================
int main(void)
{
    // 버튼 입력핀 (Arduino 10번 = ATmega328P PB2)
    DDRB &= ~(1 << PB2);  // 입력
    PORTB |= (1 << PB2);  // Pull-up

    UART0_init();

    // 타이머1 → 1ms 인터럽트
    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS11) | (1 << CS10); // CTC, 64분주
    OCR1A = 249;  // 1ms
    TIMSK1 = (1 << OCIE1A);

    sei();

    while (1)
    {
        // 버튼 눌리면 자동모드 시작
        if (!(PINB & (1 << PB2)) && autoMode == 0)
        {
            autoMode = 1;
            autoStep = 0;
        }

        if (autoMode)
        {
            runAutoSquare();
        }

        sendDroneCommand();
        _delay_ms(30);  // 전송 간격 조절
    }
}
