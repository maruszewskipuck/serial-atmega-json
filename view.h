/**
 * @file view.h
 * @brief Interfejs warstwy widoku odpowiedzialnej za obsługę rejestrów I/O.
 * @author Paw
 * @date 28 listopada 2026
 */
#ifndef VIEW_H
#define VIEW_H
#include "model.h"

#define PULLUP_MODE 0
#define PORT_C_LOCK 1

#ifdef	__cplusplus
extern "C" {
#endif

/**
 * @brief Odwzorowuje konfigurację pinu ze struktury @ref port_t na fizyczne rejestry mikrokontrolera.
 *
 * Obsługuje porty od 'A' do 'D' z uwzględnieniem ograniczeń sprzętowych:
 * - Porty A i B: piny 0–7.
 * - Port C: przy @c PORT_C_LOCK == 1 dozwolone są piny 0–1 oraz 6–7; w przeciwnym razie 0–7.
 * - Port D: dozwolone są piny 2–7 (piny 0–1 zarezerwowane dla USART).
 *
 * Dla pinu skonfigurowanego jako wyjście (@c dir != 0) ustawia kierunek w @c DDRx i stan w @c PORTx.
 * Dla pinu wejściowego (@c dir == 0) zeruje bit kierunku, konfiguruje pull-up zgodnie z @c PULLUP_MODE
 * oraz zapisuje odczytany z @c PINx stan logiczny w polu @c port->val.
 *
 * @param[in,out] port Wskaźnik na strukturę konfiguracji pinu; w trybie wejścia pole @c val zostaje zaktualizowane.
 * @return 0 w przypadku powodzenia, -1 gdy podano nieobsługiwany port lub niedozwolony numer pinu.
 */
int view_render_pin(port_t * port);

#ifdef	__cplusplus
}
#endif

#endif	/* VIEW_H */

