#include "include/gestor.h"

void* memoria_interna;
int TAM_BLOQUE;
t_list* lista_paginas;

void iniciar_memoria() {
    memoria_interna = malloc(TAM_MEMORIA);
    lista_paginas = list_create();
    int cant_paginas = TAM_MEMORIA / TAM_BLOQUE;

    for(int i=0; i < cant_paginas; i++) {
        t_pagina* pagina = malloc(sizeof(t_pagina));
        pagina->file = NULL;
        pagina->tag = NULL;
        pagina->ultimo_acceso = 0;
        pagina->uso = 0;
        pagina->modificado = 0;
        list_add(lista_paginas, pagina);
    }

    log_info(LOGGER_WORKER, "Memoria iniciada con %d bytes y %d bloques de %d bytes cada uno", TAM_MEMORIA, cant_paginas, TAM_BLOQUE);
}

void read_mem(char* file, char* tag, int base, int size) {

}

void write_mem(char* file, char* tag, int base, char* contenido) {
    
}

void flush(char* file, char* tag) {

}