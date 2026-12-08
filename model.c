

/**
 * @file model.c
 * @brief Implementacja warstwy modelu odpowiedzialnej za przechowywanie i utrwalanie konfiguracji pinów.
 */
#include "model.h"

#define MAX_PORTS 32
//#define V_2           //odkomentować, żeby sprawdzić czy zadziała tak samo
//----------------OBSŁUGA TYPU port_t---------------

//PRIVATE:
static port_t EEMEM ports_eeprom[MAX_PORTS];//deklaracja pola pamięci EEPROM
static port_t ports[MAX_PORTS] = {};//tutaj trafiają instancje obiektów z pamięci EEPROM do RAM (z tego normalnie korzystamy) PRYWATNE POLE
static model_observer_t on_change_callback = NULL;//odwzorowuje logikę programu na rejestry    PRYWATNE POLE

/**
 * @brief Wyznacza liniowy indeks pinu w wewnętrznej tablicy @c ports.
 *
 * @param port Nazwa portu (od 'A' do 'D').
 * @param pos  Numer pinu w porcie (od 0 do 7).
 * @return Indeks z zakresu 0–31 w przypadku poprawnych parametrów lub -1 przy błędnych danych.
 */
static int get_index(const char port, const char pos){
    unsigned char uport = (unsigned char)port;
    unsigned char upos = (unsigned char)pos;
    if(uport < (unsigned char)'A' || uport > (unsigned char)'D' || upos > 7U) return -1;
    int idx = (int)(uport - (unsigned char)'A') * 8 + (int)upos;
    if(idx < 0 || idx >= MAX_PORTS) return -1;
    return idx;
}



//ładniejsze funkcje
/**
 * @brief Zapisuje strukturę konfiguracji pinu spod podanego indeksu do pamięci nieulotnej EEPROM.
 *
 * @param index Indeks pinu w tablicach @c ports i @c ports_eeprom (0–31).
 */
static void save_port(int index){
    if(index < 0 || index >= MAX_PORTS) return;
    eeprom_update_block((const void *)(&ports[index]), (void *)(&ports_eeprom[index]), sizeof(port_t));//do komórek EEPROM można się dostać tylko przez bibliotekę
}

/**
 * @brief Odczytuje strukturę konfiguracji pinu spod podanego indeksu z pamięci nieulotnej EEPROM do pamięci RAM.
 *
 * @param index Indeks pinu w tablicach @c ports i @c ports_eeprom (0–31).
 */
static void load_port(int index){
    if(index < 0 || index >= MAX_PORTS) return;
    eeprom_read_block((void *)(&ports[index]), (const void *)(&ports_eeprom[index]), sizeof(port_t));//do komórek EEPROM można się dostać tylko przez bibliotekę
}

//PUBLIC:

void model_init(model_observer_t observer){
    on_change_callback = observer;//pięknie ukryty wskaźnik funkcji
    for(int i=0;i<MAX_PORTS;i++){

        load_port(i);

        char expected_port = (char)('A' + (i / 8));
        char expected_pos = (char)(i % 8);
        if(ports[i].port != expected_port || ports[i].position != expected_pos){//gdyby w EEPROM były 0xFF, 0x00 lub uszkodzone dane, to poprawiamy na sensowne wartości
            
            (ports[i]).port = expected_port; 
            (ports[i]).dir = 0;//ustawia pin domyślnie jako IN
            (ports[i]).position = expected_pos; //position = [0:7]
            (ports[i]).val = 0;// !!!!!!!!!!!!!                NIE WIEM CZY DOBRZE !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!! 

            save_port(i);

        }
        if(on_change_callback){ //tak ludzie robią, to ja też tak zrobię
            on_change_callback(ports + i);// przekazuje robotę do view
        }
        else{
            //println("e!!! brak VIEW!!!");//nullptr
            //można by dać jakieś goto: reset czy coś, ale to mało ważne
        }
    }
}



char model_update_pin(port_t *new_cfg){
    if(new_cfg == NULL){
        return -1;
    }
    if(on_change_callback){
        int i = get_index(new_cfg->port,new_cfg->position);
        if(i < 0 || i >= MAX_PORTS) return -1;
        ports[i].dir = new_cfg->dir;
        ports[i].val = new_cfg->val;
        on_change_callback(new_cfg);
        return 0;
    }
    else return -1;
        
}
char model_update_and_persist_pin(port_t *new_cfg){
    if(new_cfg == NULL){
        return -1;
    }
    if(model_update_pin(new_cfg) == 0){
        int i = get_index(new_cfg->port, new_cfg->position);
        if(i < 0 || i >= MAX_PORTS) return -1;
        save_port(i);
        return 0;
    }
    return -1;
}
char model_get_pin(char port, char pos, port_t *out_cfg){
    if(out_cfg == NULL){
        return -1;
    }
    int i = get_index(port,pos);
    if(i < 0 || i >= MAX_PORTS) return -1;
    out_cfg->dir = ports[i].dir;
    out_cfg->position = ports[i].position;
    out_cfg->port = ports[i].port;
    out_cfg->val = ports[i].val;
    return 0;   
}

//          MIEJSCE NA KOLEJNE FICZERY


//----------------KONIEC TYPU port_t---------------

