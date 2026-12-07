/**
 * @file view.c
 * @brief Implementacja warstwy widoku (sterowanie rejestrami portów AVR).
 */
#include <avr/io.h>
#include <stdlib.h>
#include "view.h"


int view_render_pin(port_t * port){//
    switch(port->port){
        case 'A':
            if(port->position < 8){
                    if(port->dir){
                        DDRA |=_BV(port->position);
                        if(port->val == 0)
                            PORTA &= ~_BV(port->position);
                        else
                        PORTA |= port->val << port->position ;
                        
                    }
                    else{
                        DDRA &= ~_BV(port->position);
                        PORTA |= PULLUP_MODE << port->position ;
                        port->val = (PINA >> port->position) & 1;
                        
                    }
                    break;
                }
            else {return -1;}
            
        case 'B':
            if(port->position < 8){
                    if(port->dir){
                        DDRB |=_BV(port->position);
                        if(port->val == 0)
                            PORTB &= ~_BV(port->position);
                        else
                        PORTB |= port->val << port->position ;
                        
                    }
                    else{
                        DDRB &= ~_BV(port->position);
                        PORTB |= PULLUP_MODE << port->position ;
                        port->val = (PINB >> port->position) & 1;
                        
                    }
                    break;
                }
            else {return -1;}
      /*     
        case 'C':
#if PORT_C_LOCK ==1
            if(port->position < 2 || (port->position > 5 && port->position<8)){
#else             
            if(port->position < 8){
#endif
                    if(port->dir){
                        DDRC |=_BV(port->position);
                        if(port->val == 0)
                            PORTC &= ~_BV(port->position);
                        else
                        PORTC |= port->val << port->position ;
                        
                    }
                    else{
                        DDRC &= ~_BV(port->position);
                        PORTC |= PULLUP_MODE << port->position ;
                        port->val = (PINC >> port->position) & 1;
                        
                    }
                    break;
                }
            else {return -1;}
            */ 
        case 'D':
            if(port->position >1 && port->position < 8){
                    if(port->dir){
                        DDRD |=_BV(port->position);
                        if(port->val == 0)
                            PORTD &= ~_BV(port->position);
                        else
                            PORTD |= port->val << port->position ;
                        
                    }
                    else{
                        DDRD &= ~_BV(port->position);
                        PORTD |= PULLUP_MODE << port->position ;
                        port->val = (PIND >> port->position) & 1;
                        
                    }
                    break;
                }
            else {return -1;}
            
        default:
            return -1;
    }
    return 0;
}