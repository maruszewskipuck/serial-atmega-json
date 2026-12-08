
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

json_t json={};//taki niby singleton
//------------------------------JSON: DEKLARACJE FUNKCJI------------------------

static int json_end_ptr_valid(const json_t *json){
    if(json == NULL || json->end_ptr == NULL){
        return 0;
    }
    uintptr_t ptr = (uintptr_t)json->end_ptr;
    uintptr_t start = (uintptr_t)json->str;
    uintptr_t limit = (uintptr_t)(json->str + (JSON_SIZE - 1));
    return (ptr >= start && ptr <= limit);
}

static size_t json_str_bounded_len(const char *str, size_t max_len){
    size_t len = 0;
    if(str == NULL){
        return 0;
    }
    while(len < max_len && str[len] != '\0'){
        len++;
    }
    return len;
}

void json_init(json_t * json){
    if(json == NULL){
        return;
    }
    memset((void*)json,'\0',sizeof(json_t));
    jsmn_init(&json->p);
    json->end_ptr = json->str;
}




int json_push_char(json_t * json,char c){
    if(json == NULL){
        return 1;
    }
    if(!json_end_ptr_valid(json)){
        json_init(json);
    }
    size_t idx = (size_t)(json->end_ptr - json->str);
    if(idx < (JSON_SIZE - 1)){
        json->str[idx] = c;
        json->str[idx + 1] = '\0';
        if(c == '{'){
            if((unsigned char)json->counter < 255U){
                json->counter++;
            }
            json->has_body = 1;
        }
        else if(c == '}'){
            if(json->counter > 0){
                json->counter--;
            }
        }
        json->end_ptr = &json->str[idx + 1];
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
 * Sprawdza, czy token @p tok ma typ @c JSMN_STRING, czy jego granice mieszczą się
 * w buforze @p str o długości @p str_len, czy długość tokenu jest równa długości napisu @p s
 * oraz czy zawartość w buforze @p str pokrywa się z @p s.
 *
 * @param str     Wskaźnik na oryginalny łańcuch źródłowy JSON.
 * @param str_len Bezpieczna długość łańcucha @p str.
 * @param tok     Wskaźnik na porównywany token JSMN.
 * @param s       Wzorcowy łańcuch znaków (klucz) do porównania.
 * @return 0 gdy token jest identyczny z napisem @p s, -1 w przeciwnym razie.
 */
static int jsoneq(const char *str, size_t str_len, const jsmntok_t *tok, const char *s) {
    if (str == NULL || tok == NULL || s == NULL) {
        return -1;
    }
    if (tok->type != JSMN_STRING || tok->start < 0 || tok->end < tok->start ||
        (size_t)tok->end > str_len) {
        return -1;
    }
    size_t tok_len = (size_t)(tok->end - tok->start);
    if (strlen(s) == tok_len &&
        strncmp(str + tok->start, s, tok_len) == 0) {
        return 0;
    }
    return -1;
}

/**
 * @brief Bezpiecznie odczytuje pojedynczy znak z tokenu wartości następującego po kluczu.
 *
 * Weryfikuje, że token wartości istnieje w granicach tablicy @c cr->json.t oraz że jego
 * indeksy mieszczą się w buforze @c cr->json.str i opisują dokładnie 1 znak.
 *
 * @param cr       Wskaźnik na strukturę kontrolera.
 * @param key_idx  Indeks tokenu klucza w tablicy @c cr->json.t.
 * @param json_len Bezpieczna długość bufora @c cr->json.str.
 * @param out_char Wskaźnik na zmienną docelową na odczytany znak.
 * @return 1 jeśli odczyt się powiódł, 0 jeśli brak tokenu wartości lub ma nieprawidłową długość/granice.
 */
static int json_extract_single_char(const controller_t *cr, int key_idx, size_t json_len, char *out_char) {
    if (cr == NULL || out_char == NULL) {
        return 0;
    }
    int val_idx = key_idx + 1;
    if (key_idx < 0 || val_idx >= cr->json.r || val_idx >= JSON_MAX_TOKENS) {
        return 0;
    }
    if (cr->json.t[key_idx].size < 1) {
        return 0;
    }
    const jsmntok_t *val_tok = &cr->json.t[val_idx];
    if (val_tok->start < 0 || val_tok->end < val_tok->start || (size_t)val_tok->end > json_len) {
        return 0;
    }
    if ((val_tok->end - val_tok->start) != 1) {
        return 0;
    }
    *out_char = cr->json.str[val_tok->start];
    return 1;
}

int json_clear(json_t * json){
    if(json == NULL){
        return -1;
    }
    json_init(json);
    return 0;
}
int json_ready(json_t * json){
    if(json == NULL){
        return 0;
    }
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
  if (cr == NULL) {
    return 0;
  }

  cr->json.str[JSON_SIZE - 1] = '\0';
  size_t json_len = json_str_bounded_len(cr->json.str, JSON_SIZE - 1);
  jsmn_init(&cr->json.p);

  cr->json.r = jsmn_parse(&cr->json.p, cr->json.str, json_len, cr->json.t,
                 JSON_MAX_TOKENS);
  if (cr->json.r < 0 || cr->json.r > JSON_MAX_TOKENS) {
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
    char value_char = 0;
    if (jsoneq(cr->json.str, json_len, &cr->json.t[i], "port") == 0) {
        if(!json_extract_single_char(cr, i, json_len, &value_char)){
            println("{\"e\":\"port.badlen\"");
            return 0;
        }
        cr->new_port.port = value_char;
      i++;
      continue;
    }
    if (jsoneq(cr->json.str, json_len, &cr->json.t[i], "dir") == 0) {
        if(!json_extract_single_char(cr, i, json_len, &value_char)){//sprawdzamy następny tag
            println("{\"e\":\"dir.badlen\"");
            return 0;
        }
        cr->new_port.dir = value_char;
        if(cr->new_port.dir>=CHAR_ZERO && cr->new_port.dir<=CHAR_ONE){//sprawdzamy, czy znak mieści się w prawidłowym zakresie
            cr->new_port.dir-=CHAR_ZERO;//przekształcenie z literalnego na numeryczne
        }
        else{
            println("{\"e\":\"dir.not0-1\"");
            return 0;
        }
      i++;
      continue;
    }
    if (jsoneq(cr->json.str, json_len, &cr->json.t[i], "val") == 0) {//val
        if(!json_extract_single_char(cr, i, json_len, &value_char)){
            println("{\"e\":\"val.badlen\"");
            return 0;
        }
        cr->new_port.val = value_char;
        if(cr->new_port.val>=CHAR_ZERO && cr->new_port.val<=CHAR_ONE){//sprawdzamy, czy znak mieści się w prawidłowym zakresie
            cr->new_port.val-=CHAR_ZERO;//przekształcenie z literalnego na numeryczne
        }
        else{
            println("{\"e\":\"val.not0-1\"");
            return 0;
        }
      i++;
      continue;
    }
    if (jsoneq(cr->json.str, json_len, &cr->json.t[i], "pos") == 0) {
        if(!json_extract_single_char(cr, i, json_len, &value_char)){//i sprawdził program następny tag, bo wiedział, że było to dobre
            println("{\"e\":\"pos.badlen\"");
            return 0;
        }
        cr->new_port.position = value_char;
        if(cr->new_port.position>=CHAR_ZERO && cr->new_port.position<=CHAR_NINE-2){//sprawdzamy, czy znak mieści się w prawidłowym zakresie (0-7)
            cr->new_port.position-=CHAR_ZERO;//przekształcenie z literalnego na numeryczne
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
    if(controller == NULL){
        return;
    }
    memset(&(controller->new_port),'\0',sizeof(port_t));
    controller->power = 0;
    if(controller_parse_json(controller)){
        if(model_update_pin(&(controller->new_port)) != 0)
            println("\"e:process\"");
    }
    //TODO POWER  
    json_clear(&controller->json);
            
}