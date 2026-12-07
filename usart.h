/**
 * @file usart.h
 * @brief Funkcje transmisji i diagnostyki przez interfejs szeregowy USART.
 * @author Paw
 * @date 7 grudnia 2026
 */
#ifndef USART_H
#define USART_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Wysyła pojedynczy znak przez interfejs szeregowy USART.
 *
 * Funkcja blokuje wykonanie do momentu zwolnienia bufora nadawczego (ustawienia flagi @c UDRE),
 * po czym wpisuje bajt @p data do rejestru nadawczego @c UDR.
 *
 * @param data Bajt (znak) przeznaczony do wysłania.
 */
void transmit_char(char data);

/**
 * @brief Wysyła łańcuch znaków zakończony znakiem pustym (`'\0'`) przez USART.
 *
 * Kolejne znaki przekazanego napisu są wysyłane synchronicznie przy użyciu @ref transmit_char.
 *
 * @param str Wskaźnik na łańcuch znaków (C-string) do wysłania.
 */
void transmit_cstr(const char *str);

/**
 * @brief Wysyła łańcuch znaków przez USART z dopisaniem znaku nowej linii (`"\r\n"`).
 *
 * @param str Wskaźnik na łańcuch znaków (C-string) do wysłania.
 */
void println(const char *str);

#ifdef __cplusplus
}
#endif

#endif /* USART_H */
