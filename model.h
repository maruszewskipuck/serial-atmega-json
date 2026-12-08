/**
 * @file model.h
 * @brief Definicje struktur oraz interfejsu publicznego warstwy modelu (zarządzanie stanem pinów i pamięcią EEPROM).
 * @author Paw
 * @date 28 listopada 2026
 */
#ifndef MODEL_H
#define	MODEL_H
#include <xc.h>
#include <avr/eeprom.h>
#define MAX_NAME

#ifdef	__cplusplus
extern "C" {
#endif
 
//------------------------------PORT: STRUKTURA--------------------------------

/**
 * @brief Struktura reprezentująca konfigurację oraz stan pojedynczego pinu I/O.
 */
typedef struct {
    char port;     /**< Nazwa portu mikrokontrolera (znak od 'A' do 'D'). */
    char position; /**< Numer pinu w obrębie portu (wartość od 0 do 7). */
    char dir;      /**< Kierunek pracy pinu (0 – wejście, wartość różna od zera – wyjście). */
    char val;      /**< Stan logiczny pinu (0 – stan niski, 1 – stan wysoki). */
}port_t;
//--------------------------PORT: DEKLARACJE FUNKCJI---------------------------

//------------------------------MODEL: STRUKTURA--------------------------------
//Z racji, że C nie jest obiektowe, to do separacji ról wystarczą jedynie osobne
//pliki i callbacki, potrzebne wtedy, gdy wymagana funkcjonalność leży
//poza odpowiedzialnością modelu. Dzięki temu będzie można łatwo
//stworzyć klienta po drugiej stronie komunikacji szeregowej, wykorzystując
//generalnie ten sam controller i model, nawet main może być podobny,
//tylko view będzie wymagać przebudowy.
    
// Callback powiadamiający "view" o zmianie konkretnego pinu
    
   

/**
 * @brief Typ funkcji zwrotnej (obserwatora) powiadamiającej warstwę widoku o zmianie konfiguracji pinu.
 *
 * @param changed_pin Wskaźnik na strukturę zmodyfikowanego pinu.
 * @return Kod statusu wykonania operacji w warstwie widoku (0 oznacza powodzenie).
 */
typedef int (*model_observer_t)(port_t *changed_pin);//ukrycie tego, że to 
//wskaźnik do funkcji
  
//--------------------------MODEL: DEKLARACJE FUNKCJI---------------------------    

/**
 * @brief Inicjalizuje warstwę modelu, wczytując konfigurację pinów z pamięci EEPROM.
 *
 * Rejestruje funkcję obserwatora odpowiedzialną za odwzorowanie zmian na rejestrach
 * sprzętowych mikrokontrolera. Następnie odczytuje z EEPROM konfigurację wszystkich pinów;
 * dla wpisów o nieprawidłowym oznaczeniu portu ustawia wartości domyślne (wejście, stan 0),
 * zapisuje je w EEPROM oraz powiadamia zarejestrowanego obserwatora.
 *
 * @param observer Wskaźnik na funkcję zwrotną aktualizującą warstwę widoku (rejestry sprzętowe).
 */
void model_init(model_observer_t observer);

/**
 * @brief Aktualizuje konfigurację wskazanego pinu w pamięci RAM i powiadamia obserwatora.
 *
 * Wyszukuje pin na podstawie pól @c port oraz @c position w strukturze @p new_cfg,
 * aktualizuje jego kierunek (@c dir) i wartość (@c val), a następnie wywołuje
 * zarejestrowaną funkcję obserwatora.
 *
 * @param new_cfg Wskaźnik na strukturę z nową konfiguracją pinu.
 * @return 0 w przypadku powodzenia, -1 gdy brak zarejestrowanego obserwatora lub podano nieprawidłowy port/pin.
 */
char model_update_pin(port_t *new_cfg);

/**
 * @brief Pobiera bieżącą konfigurację i stan wskazanego pinu z pamięci RAM.
 *
 * @param port    Nazwa portu (od 'A' do 'D').
 * @param pos     Numer pinu w porcie (od 0 do 7).
 * @param out_cfg Wskaźnik na strukturę docelową, do której zostaną skopiowane dane pinu.
 * @return 0 w przypadku powodzenia, -1 gdy podano nieprawidłowy port lub numer pinu.
 */
char model_get_pin(char port, char pos, port_t *out_cfg);

/**
 * @brief Aktualizuje konfigurację pinu i utrwala ją w pamięci EEPROM.
 *
 * @param new_cfg Wskaźnik na strukturę z nową konfiguracją pinu.
 * @return 0 w przypadku zapisania konfiguracji, -1 w przeciwnym razie.
 */
char model_update_and_persist_pin(port_t *new_cfg);



#ifdef	__cplusplus
}
#endif

#endif	/* MODEL_H */

