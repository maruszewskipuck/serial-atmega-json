/**
 * @file main.c
 * @brief Punkt wejścia aplikacji: obsługa bufora kołowego RX, przerwań USART/Timer1 oraz pętli głównej.
 * @author Paw
 * @date 21 października 2026
 */
#define TEST
#define F_CPU 3686400UL
#include <xc.h>
#include <avr/interrupt.h>
#include <avr/io.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "controller.h"
#include "model.h"
#include "view.h"
#include "usart.h"



#define USART_BAUDRATE 9600 //zaczynamy z najmniejszą możliwą prędkością transmisji
#define BAUD_PRESCALE (((F_CPU / (USART_BAUDRATE * 16UL))) - 1) //wyliczanie parametru UBRR
#define END_CHARACTER 13


volatile char events = 0;
#define MAX_PORTS 8
#define PULLUP_MODE 0
#define RX_BUFFER_READY 0
#define RX_BUFFER_OVERFLOW_FLAG 1




//************************************************
//-------------BUFORY DANYCH----------------------

//__________DEFINICJA STRUKTURY DANYCH------------

//SKORZYSTANO Z WZORCA "CIRCULAR BUFFER"

/**
 * @brief Struktura bufora kołowego (circular buffer) dla danych odbieranych szeregowo.
 */
typedef struct {//często spotykane w internecie rozwiązanie problematyki malutkiego buforka w ciasnej pamięci 
    volatile char * const buffer; /**< Wskaźnik na początek tablicy przechowującej bajty bufora. */
    volatile uint8_t head;        /**< Indeks miejsca zapisu kolejnego znaku (inkrementowany po zapisie). */
    volatile uint8_t tail;        /**< Indeks miejsca odczytu najstarszego znaku z bufora. */
    const uint8_t maxlen;         /**< Maksymalny rozmiar (pojemność tablicy) bufora kołowego. */
}circ_buff_t; 



//-------------DEKLARACJE FUNKCJI-----------------
short circ_buff_push(circ_buff_t *c, char data);
short circ_buff_pop(circ_buff_t *c, char *data);
void clock_init(void);


//-----------------BUFOR RX-DEFINICJA------------
#define RX_BYTE_SIZE 32

volatile char buffer_array[RX_BYTE_SIZE];
circ_buff_t rx_buffer = {buffer_array,0,0,RX_BYTE_SIZE};
static controller_t cr;


//-----------------FUNKCJE struktury danych-------



/**
 * @brief Wstawia pojedynczy bajt danych na koniec bufora kołowego.
 *
 * Operacja jest wykonywana w sekcji krytycznej (zapis/odtworzenie @c SREG i @c cli()),
 * aby zapobiec wyścigom z procedurą przerwania odbiorczego USART.
 *
 * @param c    Wskaźnik na strukturę bufora kołowego @ref circ_buff_t.
 * @param data Bajt (znak) przeznaczony do zapisania w buforze.
 * @return 0 w przypadku powodzenia, -1 gdy bufor jest przepełniony lub ma nieprawidłowy stan.
 */
short circ_buff_push(circ_buff_t *c, char data){
    if(c == NULL || c->buffer == NULL || c->maxlen == 0){
        return -1;
    }
    uint8_t sreg = SREG;
    cli();//wstrzymanie obsługi przerwań na czas dostępu do zmiennych dostępnych dla przerwania RX
    uint8_t head = c->head;
    uint8_t tail = c->tail;
    if(head >= c->maxlen || tail >= c->maxlen){
        c->head = 0;
        c->tail = 0;
        SREG = sreg;
        return -1;
    }
    uint8_t next = (uint8_t)(head + 1U);
    if(next >= c->maxlen){// domknięcie pętli indeksowej 
        next = 0;
    }
    if(next == tail){//błąd bufora - BUFOR PRZEPEŁNIONY
        SREG = sreg;
        return -1;
    }
    
    c->buffer[head] = data;
    c->head = next;
    SREG = sreg;
    return 0;//sukces
}

/**
 * @brief Pobiera najstarszy bajt danych z początku bufora kołowego.
 *
 * Operacja jest chroniona sekcją krytyczną (zapis/odtworzenie @c SREG i @c cli())
 * przed równoczesnym dostępem ze strony przerwania USART.
 *
 * @param      c    Wskaźnik na strukturę bufora kołowego @ref circ_buff_t.
 * @param[out] data Wskaźnik na zmienną, do której zostanie zapisany odczytany bajt.
 * @return 0 w przypadku powodzenia, -1 gdy bufor jest pusty lub ma nieprawidłowy stan.
 */
short circ_buff_pop(circ_buff_t *c, char *data) {
    if(c == NULL || c->buffer == NULL || c->maxlen == 0 || data == NULL){
        return -1;
    }
    uint8_t sreg = SREG;
    cli();
    uint8_t head = c->head;
    uint8_t tail = c->tail;
    if(head >= c->maxlen || tail >= c->maxlen){
        c->head = 0;
        c->tail = 0;
        SREG = sreg;
        return -1;
    }
    if(head == tail){//BUFOR PUSTY
        SREG = sreg;
        return -1;
    }
    uint8_t next = (uint8_t)(tail + 1U);
    if(next >= c->maxlen){//domknięcie pętli indeksowej dla indeksu tail
        next = 0;
    }
    *data = c->buffer[tail];
    c->tail = next;
    SREG = sreg;
    return 0;
}
/**
 * @brief Sprawdza, czy w buforze kołowym znajdują się nieodczytane dane.
 *
 * @param c Wskaźnik na strukturę bufora kołowego @ref circ_buff_t.
 * @return 1 jeśli bufor zawiera co najmniej jeden bajt (@c head != tail), 0 gdy jest pusty.
 */
int hasNext(circ_buff_t *c){
    if(c == NULL || c->buffer == NULL || c->maxlen == 0){
        return 0;
    }
    uint8_t sreg = SREG;
    cli();
    uint8_t head = c->head;
    uint8_t tail = c->tail;
    if(head >= c->maxlen || tail >= c->maxlen){
        c->head = 0;
        c->tail = 0;
        SREG = sreg;
        return 0;
    }
    int has_data = (head != tail) ? 1 : 0;
    SREG = sreg;
    return has_data;
}
//-----------KONIEC BLOKU BUFORÓW-------------------

/**
 * @brief Funkcja pomocnicza inicjalizacji zegara (obecnie zaślepka z instrukcją @c NOP).
 */
void clock_init(void)
{
    NOP();//nie rób nic, ale daj się debugować
}


/**
 * @brief Inicjalizuje interfejs komunikacji szeregowej USART mikrokontrolera AVR.
 *
 * Konfiguruje rejestr dzielnika prędkości transmisji (@c UBRRL na podstawie @c BAUD_PRESCALE),
 * uruchamia odbiornik i nadajnik (@c RXEN, @c TXEN), włącza przerwanie zakończenia odbioru (@c RXCIE)
 * oraz ustawia format ramki na 8 bitów danych (@c UCSZ0, @c UCSZ1).
 *
 * @param ubrr Wartość dzielnika prędkości transmisji UBRR (obecnie w ciele funkcji używane jest makro @c BAUD_PRESCALE).
 */
void serial_init(unsigned short ubrr){//sztywna konfiguracja  
    (void)ubrr;
    //UBRRH = BAUD_PRESCALE >> 8;
    UBRRL = BAUD_PRESCALE;
    UCSRB |= (_BV(RXEN)|_BV(TXEN)); //włączanie komunikacji szeregowej
    UCSRB |= (_BV(RXCIE)/*|_BV(TXCIE)*/);//włączanie przerwań gotowości
    UCSRC |= (_BV(URSEL)|_BV(UCSZ0)|_BV(UCSZ1)); //ustawienie transmisji 8 bitów
}
/**
 * @brief Procedura obsługi przerwania przepełnienia licznika Timer1.
 *
 * Obecnie pełni funkcję testową, wysyłając znak '*' przez interfejs USART.
 */
ISR (TIMER1_OVF_vect)
{
    transmit_char('*');//test
}


/**
 * @brief Procedura obsługi przerwania zakończenia odbioru bajtu przez USART.
 *
 * Odczytuje odebrany znak z rejestru @c UDR i zapisuje go bezpośrednio do bufora kołowego
 * @c rx_buffer. Po odebraniu znaku terminującego `'\0'` ustawia flagę @c RX_BUFFER_READY,
 * a w przypadku przepełnienia bufora ustawia flagę @c RX_BUFFER_OVERFLOW_FLAG w zmiennej @c events.
 */
ISR(USART_RXC_vect){
    char data = UDR;
    if(data == 0)        //przyjęto, że znak '\0' oznacza koniec transmisji
        events |= _BV(RX_BUFFER_READY);
    if(rx_buffer.buffer == NULL || rx_buffer.maxlen == 0){
        return;
    }
    uint8_t head = rx_buffer.head;
    uint8_t tail = rx_buffer.tail;
    if(head >= rx_buffer.maxlen || tail >= rx_buffer.maxlen){
        rx_buffer.head = 0;
        rx_buffer.tail = 0;
        events |= _BV(RX_BUFFER_OVERFLOW_FLAG);
        return;
    }
    uint8_t next = (uint8_t)(head + 1U);
    if(next >= rx_buffer.maxlen){// domknięcie pętli indeksowej 
        next = 0;
    }
    if(next == tail){//błąd bufora - BUFOR PRZEPEŁNIONY: odrzuć bajt, nie nadpisuj nieodczytanych danych
        events |= _BV(RX_BUFFER_OVERFLOW_FLAG);
        return;
    }
    
    rx_buffer.buffer[head] = data;
    rx_buffer.head = next;
}

//TODO ALL
/*
short receive_cstr(const char* str, size_t sz){
    short i = 0;
    char next;
    for(i;i++;i<sz){
       if(circ_buff_pop(rx_buffer,&next))
    }
}
  */

/**
 * @brief Główna funkcja programu.
 *
 * Inicjalizuje interfejs szeregowy USART oraz warstwę modelu z obserwatorem @ref view_render_pin,
 * włącza globalne przerwania (@c sei()), a następnie w nieskończonej pętli przenosi znaki
 * z bufora odbiorczego @c rx_buffer do bufora JSON kontrolera i wywołuje @ref controller_process
 * po skompletowaniu pełnego komunikatu JSON.
 *
 * @return Kod zakończenia programu (0; funkcja w normalnym trybie pracy nigdy nie kończy pętli głównej).
 */
int main(){
    serial_init(BAUD_PRESCALE);
    model_init(view_render_pin);
    memset(&cr, 0, sizeof(cr));
    json_init(&cr.json);
    //clock_init();
    sei();
    
    while(true){
        while(hasNext(&rx_buffer)){
            char c = 0;
            if(circ_buff_pop(&rx_buffer,&c) == 0){
                json_push_char(&cr.json,c);
                if(json_ready(&cr.json)){
                    controller_process(&cr);
                }
            }
        }
    }


    return 0;
}
