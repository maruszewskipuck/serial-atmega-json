/**
 * @file controller.h
 * @brief Definicje struktur i interfejsu warstwy kontrolera (buforowanie i parsowanie komunikatów JSON).
 * @author Paw
 * @date 28 listopada 2026
 */

#ifndef CONTROLLER_H
#define	CONTROLLER_H

#define JSMN_HEADER
#include "jsmn.h"
#undef JSMN_HEADER
#include <string.h>
#include <stdint.h>
#include <avr/io.h>
#include <stdlib.h>
#include "model.h"
#include "view.h"
#include "usart.h"
#define JSON_SIZE 128
#define JSON_MAX_TOKENS 32
#define CHAR_ZERO 48
#define CHAR_ONE 49
#define CHAR_NINE 57

/* Compact serial debug/status codes (see README.md for full descriptions) */
#define LOG_OK            "!K"
#define LOG_ERR_TOO_LONG  "!L"
#define LOG_ERR_JSON      "!J"
#define LOG_ERR_NOT_OBJ   "!O"
#define LOG_ERR_PORT_LEN  "!P"
#define LOG_ERR_DIR_LEN   "!D"
#define LOG_ERR_DIR_RANGE "!d"
#define LOG_ERR_VAL_LEN   "!V"
#define LOG_ERR_VAL_RANGE "!v"
#define LOG_ERR_POS_LEN   "!S"
#define LOG_ERR_POS_RANGE "!s"
#define LOG_ERR_PROCESS   "!E"



#ifdef	__cplusplus
extern "C" {
#endif
//------------------------------JSON: STRUKTURA---------------------------------
    
/**
 * @brief Struktura przechowująca bufor odbieranego komunikatu JSON oraz stan parsera JSMN.
 */
typedef struct {
    char str [JSON_SIZE]; /**< Bufor znakowy na przychodzący komunikat JSON. */
    char * end_ptr;       /**< Wskaźnik na bieżącą pozycję zapisu (koniec napisu) w buforze @c str. */
    char counter;         /**< Licznik bieżącego poziomu zagnieżdżenia nawiasów klamrowych ('{' / '}'). */
    int r;                /**< Liczba tokenów zwrócona przez @c jsmn_parse (lub ujemny kod błędu). */
    char has_body;        /**< Flaga informująca o odebraniu co najmniej jednego otwierającego nawiasu '{'. */
    jsmn_parser p;        /**< Instancja parsera JSMN. */
    jsmntok_t t[JSON_MAX_TOKENS]; /**< Tablica wyodrębnionych tokenów JSON. */
}json_t;

/**
 * @brief Struktura stanu kontrolera łącząca bufor JSON z tymczasowymi danymi sterującymi.
 */
typedef struct{
    json_t json;     /**< Bufor oraz stan parsera bieżącego komunikatu JSON. */
    port_t new_port; /**< Tymczasowa konfiguracja pinu odczytana z ostatniego komunikatu JSON. */
    wchar_t power;   /**< Wartość wypełnienia sygnału PWM. */
}controller_t;

/**
 * @brief Inicjalizuje strukturę bufora JSON i resetuje wewnętrzny parser JSMN.
 *
 * Zeruje całą zawartość struktury @p json, wywołuje @c jsmn_init oraz ustawia
 * wskaźnik @c end_ptr na początek tablicy @c str.
 *
 * @param json Wskaźnik na inicjalizowaną strukturę @ref json_t.
 */
void json_init(json_t * json);

/**
 * @brief Czyści zawartość bufora JSON i przywraca jego stan początkowy.
 *
 * Działanie funkcji polega na ponownym wywołaniu @ref json_init.
 *
 * @param json Wskaźnik na strukturę @ref json_t do wyczyszczenia.
 * @return Zawsze zwraca 0.
 */
int json_clear(json_t * json);

/**
 * @brief Dopisuje pojedynczy znak do bufora JSON i śledzi zamykanie obiektu.
 *
 * Znak zostaje dopisany na koniec bufora wraz ze znakiem kończącym `'\0'`.
 * Znak '{' zwiększa licznik zagnieżdżenia i ustawia flagę @c has_body, natomiast '}'
 * zmniejsza licznik. Po przekroczeniu rozmiaru @c JSON_SIZE wysyłany jest komunikat błędu
 * przez USART, a bufor zostaje wyczyszczony.
 *
 * @param json Wskaźnik na strukturę @ref json_t.
 * @param c    Odebrany znak do dopisania.
 * @return 0 w przypadku powodzenia, 1 w przypadku przepełnienia bufora.
 */
int json_push_char(json_t * json,char c);

/**
 * @brief Sprawdza, czy w buforze znajduje się kompletny komunikat JSON gotowy do parsowania.
 *
 * Komunikat uznawany jest za gotowy, gdy odebrano przynajmniej jeden znak '{' (@c has_body == 1)
 * i wszystkie otwarte nawiasy klamrowe zostały zamknięte (@c counter == 0).
 *
 * @param json Wskaźnik na strukturę @ref json_t.
 * @return 1 jeśli komunikat jest kompletny i gotowy do przetworzenia, 0 w przeciwnym razie.
 */
int json_ready(json_t * json);

/**
 * @brief Wykonuje pojedynczy cykl przetwarzania odebranego komunikatu JSON w kontrolerze.
 *
 * Zeruje pola robocze kontrolera (@c new_port, @c power), parsuje bufor JSON,
 * zleca aktualizację pinu w warstwie modelu (@ref model_update_pin), a następnie
 * czyści bufor JSON (@ref json_clear).
 *
 * @param controller Wskaźnik na strukturę @ref controller_t.
 */
void controller_process(controller_t * controller );


extern json_t json;//taki niby singleton


#ifdef	__cplusplus
}
#endif

#endif	/* CONTROLLER_H */
