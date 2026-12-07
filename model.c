

/**
 * @file model.c
 * @brief Implementacja warstwy modelu odpowiedzialnej za przechowywanie i utrwalanie konfiguracji pinów.
 */
#include "model.h"

#define MAX_PORTS 32
//#define V_2           //odkomentowac zeby sprawdzic czy zadziala tak samo
//----------------OBSLUGA TYPU port_t---------------

//PRIVATE:
static port_t EEMEM ports_eeprom[MAX_PORTS];//deklaracja pola pamieci EEPROM
static port_t ports[MAX_PORTS] = {};//tutaj trafiaja instancje obiektow z pamieci EEPROM do RAM(z tego normalnie korzystamy) PRYWATNE POLE
static model_observer_t on_change_callback = NULL;//odwzorowuje logike programu na rejsestry    PRYWATNE POLE

/**
 * @brief Wyznacza liniowy indeks pinu w wewnętrznej tablicy @c ports.
 *
 * @param port Nazwa portu (od 'A' do 'D').
 * @param pos  Numer pinu w porcie (od 0 do 7).
 * @return Indeks z zakresu 0–31 w przypadku poprawnych parametrów lub -1 przy błędnych danych.
 */
static int get_index(const char port, const char pos){
    if(port<'A' || port >'D' || pos > 7) return -1;
    else return (port -'A') * 8 + pos;// przy zalozeniu poprawnej kolejnosci w pamieci to powinno dzialac
}



//ladniejsze funkcje
/**
 * @brief Zapisuje strukturę konfiguracji pinu spod podanego indeksu do pamięci nieulotnej EEPROM.
 *
 * @param index Indeks pinu w tablicach @c ports i @c ports_eeprom (0–31).
 */
static void save_port(int index){
    if(index < 0 || index >= MAX_PORTS) return;
    eeprom_update_block((const void *)(&ports[index]), (void *)(&ports_eeprom[index]), sizeof(port_t));//do komorek EEPROM mozna sie dostac tylko przez biblioteke
}

/**
 * @brief Odczytuje strukturę konfiguracji pinu spod podanego indeksu z pamięci nieulotnej EEPROM do pamięci RAM.
 *
 * @param index Indeks pinu w tablicach @c ports i @c ports_eeprom (0–31).
 */
static void load_port(int index){
    if(index < 0 || index >= MAX_PORTS) return;
    eeprom_read_block((void *)(&ports[index]), (const void *)(&ports_eeprom[index]), sizeof(port_t));//do komorek EEPROM mozna sie dostac tylko przez biblioteke
}

//PUBLIC:

void model_init(model_observer_t observer){
    on_change_callback = observer;//pieknie ukryty wskaznik funkcji
    for(int i=0;i<MAX_PORTS;i++){

        load_port(i);

        if(ports[i].port <'A' || ports[i].port > 'D' ){//gdyby w EEPROM byly 0xFF, lub 0x00, to poprawiamy na sensowne wartosci
            
            (ports[i]).port = 'A'+ (i / 8); 
            (ports[i]).dir = 0;//ustawia pin domyslnie jako IN
            (ports[i]).position = i % 8; //position = [0:8]
            (ports[i]).val = 0;// !!!!!!!!!!!!!                NIE WIEM CZY DOBRZE !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!! 

            save_port(i);

        }
        if(on_change_callback){ //tak ludzie robia to ja tez tak zrobie
            on_change_callback(ports + i);// przekazuje robote do view
        }
        else{
            //println("e!!! brak VIEW!!!");//nullptr
            //mozna by dac jakies goto: reset czy cos ale to malo wazne
        }
    }
}



char model_update_pin(port_t *new_cfg){
    if(on_change_callback){
        int i = get_index(new_cfg->port,new_cfg->position);
        if(i== -1) return i;
        ports[i].dir = new_cfg->dir;
        ports[i].val = new_cfg->val;
        on_change_callback(new_cfg);
        return 0;
    }
    else return -1;
        
}
char model_update_and_persist_pin(port_t *new_cfg){
    if(model_update_pin(new_cfg) == 0){
        int i = get_index(new_cfg->port, new_cfg->position);
        save_port(i);
        return 0;
    }
    return -1;
}
char model_get_pin(char port, char pos, port_t *out_cfg){
    int i = get_index(port,pos);
    if(i == -1) return -1;
    out_cfg->dir = ports[i].dir;
    out_cfg->position = ports[i].position;
    out_cfg->port = ports[i].port;
    out_cfg->val = ports[i].val;
    return 0;   
}

//          MIEJSCE NA KOLEJNE FICZERY


//----------------KONIEC TYPU port_t---------------

