
/**
 * @file controller.c
 * @brief Implementacja bufora JSON oraz logiki przetwarzania żądań w warstwie kontrolera.
 */
#include "jsmn.h"
#include "controller.h"


typedef struct{
    char* key;
    char* value;
    
}json_mapping_t;




enum request{
    CONTROLLER_UPDATE_PORT = 0
};

enum mapping{
    MAPPING_UNDEFINED = 0,
    MAPPING_STRING =    1,
    MAPPING_INT =       2,
    MAPPING_CHARACTER = 3
};

controller_t controller={};//taki niby singleton
//------------------------------JSON: DEKLARACJE FUNKCJI------------------------



void json_init(json_t * json){
    memset((void*)json,'\0',sizeof(json_t));
     jsmn_init(&json->p);
    json->end_ptr = json->str;
}




int json_push_char(json_t * json,char c){
    if(json->end_ptr< json->str+JSON_SIZE){
        *json->end_ptr = c;
        *(json->end_ptr+1)= 0;
        if(*json->end_ptr =='{'){
            json->counter ++;
            json->has_body = 1;
        }
        else if(*(json->end_ptr) =='}')
            json->counter--;
        json->end_ptr++;
        return 0;  
    }else{
        println("e: data too long");
        json_clear(json);
        return 1;
    }
  
}
/**
 * @brief Porównuje token łańcuchowy JSMN z podanym wzorcowym napisem.
 *
 * Sprawdza, czy token @p tok ma typ @c JSMN_STRING, czy jego długość jest równa
 * długości napisu @p s oraz czy zawartość w buforze @p str pokrywa się z @p s.
 *
 * @param str Wskaźnik na oryginalny łańcuch źródłowy JSON.
 * @param tok Wskaźnik na porównywany token JSMN.
 * @param s   Wzorcowy łańcuch znaków (klucz) do porównania.
 * @return 0 gdy token jest identyczny z napisem @p s, -1 w przeciwnym razie.
 */
static int jsoneq(char *str, jsmntok_t *tok ,char *s) {
    if (tok->type == JSMN_STRING && (int)strlen((const char *)s) == tok->end - tok->start &&
      strncmp((const char*)str + tok->start, s, tok->end - tok->start) == 0) {
    return 0;
  }
  return -1;
}
int json_clear(json_t * json){
    json_init(json);
    return 0;
}
int json_ready(json_t * json){
    if(json->counter == 0  && json->has_body == 1 ){
        return 1;
    }
    else return 0;
}



/**
 * @brief Parsuje komunikat JSON z bufora kontrolera i wypełnia strukturę @c new_port.
 *
 * Wykorzystuje bibliotekę JSMN do tokenizacji bufora @c cr->json.str, weryfikuje czy
 * głównym elementem jest obiekt JSON, a następnie odczytuje i waliduje klucze:
 * - @c "port" – pojedynczy znak oznaczający port,
 * - @c "dir"  – cyfra '0' lub '1' określająca kierunek pinu,
 * - @c "val"  – cyfra '0' lub '1' określająca stan logiczny pinu,
 * - @c "pos"  – cyfra '0'–'7' określająca numer pinu.
 *
 * W przypadku błędu składni, długości lub zakresu wartości wysyła komunikat błędu przez @ref println.
 *
 * @param cr Wskaźnik na strukturę kontrolera @ref controller_t.
 * @return 1 w przypadku poprawnego sparsowania obiektu JSON, 0 w razie błędu.
 */
static int controller_parse_json(controller_t * cr ){
    
  cr->json.r = jsmn_parse(&cr->json.p, cr->json.str, strlen(cr->json.str), cr->json.t,
                 sizeof(cr->json.t) / sizeof(cr->json.t[0]));
  if (cr->json.r < 0) {
    println("Failed to parse JSON:");
    return 0;
  }

  /* Assume the top-level element is an object */
  if (cr->json.r < 1 || cr->json.t[0].type != JSMN_OBJECT) {
    println("Object expected");
    return 0;
  }
  
  //to czego nie szukamy to nas nie obchodzi
  for (int i = 1; i < cr->json.r; i++) {
    /*if (jsoneq(JSON_STRING, &t[i], "name") == 0) {
        if(t[i+1].end-t[i+1].start>MAX_NAME){
            println("{\"e\":\"tldr\"");
            return 0;
        }
      println(strncpy(name,(const char*)(JSON_STRING + t[i+1].start),(size_t)(t[i+1].end - t[i+1].start)));
      i++;
      continue;
    }*/ 
    if (jsoneq(cr->json.str, &cr->json.t[i], "port") == 0) {
        if(cr->json.t[i+1].end-cr->json.t[i+1].start!=1){
            println("{\"e\":\"port.badlen\"");
            return 0;
        }
        cr->new_port.port = *(cr->json.str+cr->json.t[i+1].start);
      i++;
      continue;
    }
    if (jsoneq(cr->json.str, &cr->json.t[i], "dir") == 0) {
        if(cr->json.t[i+1].end-cr->json.t[i+1].start!=1){//sprawdzamy nastepny tag
            println("{\"e\":\"dir.badlen\"");
            return 0;
        }
        cr->new_port.dir= cr->json.str[cr->json.t[i+1].start];
        if(cr->new_port.dir>=CHAR_ZERO && cr->new_port.dir<=CHAR_ONE){//sprawdzamy czy znak miesci sie w prawidlowym zakresie
            cr->new_port.dir-=CHAR_ZERO;//przeksztalcenie z literalnego na numeryczne
        }
        else{
            println("{\"e\":\"dir.not0-1\"");
            return 0;
        }
      i++;
      continue;
    }
    if (jsoneq(cr->json.str, &cr->json.t[i], "val") == 0) {//val
        if(cr->json.t[i+1].end-cr->json.t[i+1].start!=1){
            println("{\"e\":\"val.badlen\"");
            return 0;
        }
        cr->new_port.val= cr->json.str[cr->json.t[i+1].start];
        if(cr->new_port.val>=CHAR_ZERO && cr->new_port.val<=CHAR_ONE){//sprawdzamy czy znak miesci sie w prawidlowym zakresie
            cr->new_port.val-=CHAR_ZERO;//przeksztalcenie z literalnego na numeryczne
        }
        else{
            println("{\"e\":\"val.not0-1\"");
            return 0;
        }
      i++;
      continue;
    }
    if (jsoneq(cr->json.str, &cr->json.t[i], "pos") == 0) {
        if(cr->json.t[i+1].end-cr->json.t[i+1].start!=1){//i sprawdzil program nastepny tag bo wiedzial ze bylo to dobre
            println("{\"e\":\"pos.badlen\"");
            return 0;
        }
        cr->new_port.position= cr->json.str[cr->json.t[i+1].start];
        if(cr->new_port.position>=CHAR_ZERO && cr->new_port.position<=CHAR_NINE-2){//sprawdzamy czy znak miesci sie w prawidlowym zakresie(0-7)
            cr->new_port.position-=CHAR_ZERO;//przeksztalcenie z literalnego  na numeryczne
        }
        else{//poza zakresem
            println("{\"e\":\"pos.not0-7\"");
            return 0;
        }
      i++;
      continue;
    }
    
  }
  println("JSMN dziala!!!");
  return 1;
  
}

void controller_process(controller_t * controller){//pojedynczy cykl kontrolera
    memset(&(controller->new_port),'\0',sizeof(port_t));
    controller->power = 0;
    controller_parse_json(controller);
    if(!model_update_pin(&(controller->new_port)))
        println("\"e:process\"");
    //TODO POWER  
    json_clear(&controller->json);
            
}