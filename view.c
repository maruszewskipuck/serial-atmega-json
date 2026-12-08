/**
 * @file view.c
 * @brief Implementacja warstwy widoku (sterowanie rejestrami portów AVR).
 */
#include <avr/io.h>
#include <stdlib.h>
#include "view.h"


int view_render_pin(port_t * port){//
    if(port == NULL){
        return -1;
    }
    unsigned char pos = (unsigned char)port->position;
    switch(port->port){
        case 'A':
            if(pos < 8U){
                    if(port->dir){
                        DDRA |= _BV(pos);
                        if(port->val == 0)
                            PORTA &= ~_BV(pos);
                        else
                            PORTA |= _BV(pos);
                        
                    }
                    else{
                        DDRA &= ~_BV(pos);
                        PORTA |= (unsigned char)(PULLUP_MODE << pos);
                        port->val = (PINA >> pos) & 1;
                        
                    }
                    break;
                }
            else {return -1;}
            
        case 'B':
            if(pos < 8U){
                    if(port->dir){
                        DDRB |= _BV(pos);
                        if(port->val == 0)
                            PORTB &= ~_BV(pos);
                        else
                            PORTB |= _BV(pos);
                        
                    }
                    else{
                        DDRB &= ~_BV(pos);
                        PORTB |= (unsigned char)(PULLUP_MODE << pos);
                        port->val = (PINB >> pos) & 1;
                        
                    }
                    break;
                }
            else {return -1;}
      /*     
        case 'C':
#if PORT_C_LOCK ==1
            if(pos < 2U || (pos > 5U && pos < 8U)){
#else             
            if(pos < 8U){
#endif
                    if(port->dir){
                        DDRC |= _BV(pos);
                        if(port->val == 0)
                            PORTC &= ~_BV(pos);
                        else
                            PORTC |= _BV(pos);
                        
                    }
                    else{
                        DDRC &= ~_BV(pos);
                        PORTC |= (unsigned char)(PULLUP_MODE << pos);
                        port->val = (PINC >> pos) & 1;
                        
                    }
                    break;
                }
            else {return -1;}
            */ 
        case 'D':
            if(pos > 1U && pos < 8U){
                    if(port->dir){
                        DDRD |= _BV(pos);
                        if(port->val == 0)
                            PORTD &= ~_BV(pos);
                        else
                            PORTD |= _BV(pos);
                        
                    }
                    else{
                        DDRD &= ~_BV(pos);
                        PORTD |= (unsigned char)(PULLUP_MODE << pos);
                        port->val = (PIND >> pos) & 1;
                        
                    }
                    break;
                }
            else {return -1;}
            
        default:
            return -1;
    }
    return 0;
}