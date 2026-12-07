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
//#include <stdlib.h>
#include<stdbool.h>
#include "controller.h"
#include "model.h"
#include "view.h"
#include "usart.h"



#define USART_BAUDRATE 9600 //zaczynamy z najmniejsza mozliwa predkoscia transmisji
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
typedef struct {//czesto spotykane w internecie rozwiazanie problematyki malutkiego buforka w ciasnej pamieci 
    volatile char * const buffer; /**< Wskaźnik na początek tablicy przechowującej bajty bufora. */
    volatile short head;          /**< Indeks miejsca zapisu kolejnego znaku (inkrementowany po zapisie). */
    volatile short tail;          /**< Indeks miejsca odczytu najstarszego znaku z bufora. */
    const short maxlen;           /**< Maksymalny rozmiar (pojemność tablicy) bufora kołowego. */
}circ_buff_t; 



//-------------DEKLARACJE FUNKCJI-----------------
short circ_buff_push(circ_buff_t *c, char data);
short circ_buff_pop(circ_buff_t *c, char *data);
void clock_init(void);


//-----------------BUFOR RX-DEFINICJA------------
#define RX_BYTE_SIZE 8

volatile char buffer_array[RX_BYTE_SIZE];
circ_buff_t rx_buffer = {buffer_array,0,0,RX_BYTE_SIZE};


//-----------------FUNKCJE struktury danych--------------



/**
 * @brief Wstawia pojedynczy bajt danych na koniec bufora kołowego.
 *
 * Operacja jest wykonywana w sekcji krytycznej (tymczasowe wyłączenie przerwań przez @c cli()/@c sei()),
 * aby zapobiec wyścigom z procedurą przerwania odbiorczego USART.
 *
 * @param c    Wskaźnik na strukturę bufora kołowego @ref circ_buff_t.
 * @param data Bajt (znak) przeznaczony do zapisania w buforze.
 * @return 0 w przypadku powodzenia, -1 gdy bufor jest przepełniony.
 */
short circ_buff_push(circ_buff_t *c, char data){
    short next;
    cli();//wstrzymanie obslugi przerwan na czas dostepu do zmiennych dostepnych dla przerwania RX
    next = c->head +1;
    if(next >= c->maxlen){// domkniecie petli indeksowej 
        next = 0;
    }
    if(next == c->tail){//blad bufora- BUFOR PRZEPELNIONY -TODO - koniecznie przetestowac dla roznych rozmiarow i BAUDrate!!!
        sei();
        return -1;
    }
    
    c->buffer[c->head] = data;
    c->head = next;
    sei();
    return 0;//sukces
}

/**
 * @brief Pobiera najstarszy bajt danych z początku bufora kołowego.
 *
 * Operacja jest chroniona sekcją krytyczną (@c cli()/@c sei()) przed równoczesnym dostępem
 * ze strony przerwania USART.
 *
 * @param      c    Wskaźnik na strukturę bufora kołowego @ref circ_buff_t.
 * @param[out] data Wskaźnik na zmienną, do której zostanie zapisany odczytany bajt.
 * @return 0 w przypadku powodzenia, -1 gdy bufor jest pusty.
 */
short circ_buff_pop(circ_buff_t *c, char *data) {
    int next;
    cli();
    if(c->head == c->tail){//BUFOR PUSTY koniecznie sprawdzic warunek przy odbiorze znaku -inaczej pojawia sis trudne bugi!!!
        sei();
        return -1;
    }
    next = c->tail + 1;
    if(next >= c->maxlen){//domkniecie petli indeksowej dla indeksu tail
        next = 0;
    }
    *data = c->buffer[c->tail];
    c->tail = next;
    sei();
    return 0;
}
/**
 * @brief Sprawdza, czy w buforze kołowym znajdują się nieodczytane dane.
 *
 * @param c Wskaźnik na strukturę bufora kołowego @ref circ_buff_t.
 * @return 1 jeśli bufor zawiera co najmniej jeden bajt (@c head != tail), 0 gdy jest pusty.
 */
int hasNext(circ_buff_t *c){
    if(c->head ==c->tail){
        return 0;
    }
    else return 1;
}
//-----------KONIEC BLOKU BUFOROW-------------------

/**
 * @brief Funkcja pomocnicza inicjalizacji zegara (obecnie zaślepka z instrukcją @c NOP).
 */
void clock_init(void)
{
    NOP();//nie rob nic ale daj si? debugowac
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
    //UBRRH = BAUD_PRESCALE >> 8;
    UBRRL = BAUD_PRESCALE;
    UCSRB |= (_BV(RXEN)|_BV(TXEN)); //wlaczanie komunikacji szeregowej
    UCSRB |= (_BV(RXCIE)/*|_BV(TXCIE)*/);//wlaczanie przerwan gotowosci
    UCSRC |= (_BV(URSEL)|_BV(UCSZ0)|_BV(UCSZ1)); //ustawienie transmisji 8 bitow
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
    short next;
    if(data == 0)        //przyjeto, ze znak '\0' oznacza koniec transmisji
        events |= _BV(RX_BUFFER_READY);  //
    next = rx_buffer.head +1;
    if(next >= rx_buffer.maxlen){// domkni?cie p?tli indeksowej 
        next = 0;
    }
    if(next == rx_buffer.tail){//b??d bufora- BUFOR PRZEPE?NIONY -   TODO - koniecznie przetestowa? dla r�?nych rozmiar�w i BAUDrate!!!
        events |=_BV(RX_BUFFER_OVERFLOW_FLAG);
    }
    
    rx_buffer.buffer[rx_buffer.head] = (volatile short)data;
    rx_buffer.head = (volatile short)next;   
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
    controller_t cr = {};
    //clock_init();
    sei();
    
    while(true){
        while(hasNext(&rx_buffer)){
            char c = 0;
            circ_buff_pop(&rx_buffer,&c);
            json_push_char(&cr.json,c);
        }
        if(json_ready(&cr.json)){
            controller_process(&cr);
        }
    }


    return 0;
}