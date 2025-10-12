#include "include/gestor.h"

void* memoria_interna;
int TAM_BLOQUE;
int frames_desponibles;
int frames_totales;
int posicion_clock = 0;
t_list* lista_frames;
t_list* lista_tablas_paginas;

void iniciar_memoria() {
    memoria_interna = malloc(TAM_MEMORIA);
    lista_frames = list_create();
    lista_tablas_paginas = list_create();
    int cant_frames = TAM_MEMORIA / TAM_BLOQUE;
    frames_desponibles = cant_frames;
    frames_totales = cant_frames;

    for(int i=0; i < cant_frames; i++) {
        t_frame* frame = malloc(sizeof(t_frame));
        frame->file = NULL;
        frame->tag = NULL;

        frame->ultimo_acceso = 0;
        frame->bit_uso = 0;
        frame->bit_modificado = 0;
        list_add(lista_frames, frame);
    }

    log_info(LOGGER_WORKER, "Memoria iniciada con %d bytes y %d frames de %d bytes cada uno", TAM_MEMORIA, cant_frames, TAM_BLOQUE);
}

void read_mem(char* file, char* tag, int base, int size) {
    


}

void write_mem(char* file, char* tag, int base, char* contenido) {
    t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);
    if(tabla == NULL) {
        log_warning(LOGGER_WORKER, "No hay paginas cargadas en memoria para %s:%s", file, tag);
        int paginas_necesarias = floor(strlen(contenido) + base / TAM_BLOQUE) + 1;
        remplazo_paginas(file, tag, paginas_necesarias);
    }
}

t_tabla_pagina* buscar_tabla_paginas(char* file, char* tag) {
    for(int i=0; i < list_size(lista_tablas_paginas); i++) {
        t_tabla_pagina* tabla = list_get(lista_tablas_paginas, i);
        if(strcmp(tabla->file, file) == 0 && strcmp(tabla->tag, tag) == 0) {
            return tabla;
        }
    }
    return NULL;
}

void remplazo_paginas(char* file, char* tag, int paginas_necesarias) {
    t_tabla_pagina* tabla_pagina = malloc(sizeof(t_tabla_pagina));
    tabla_pagina->file = strdup(file);
    tabla_pagina->tag = strdup(tag);
    tabla_pagina->paginas = list_create();

    for(int i=1; i <= paginas_necesarias; i++) {
        if(frames_desponibles > 0) {
            if(asignar_frame_libre(tabla_pagina) == 0) {
                log_error(LOGGER_WORKER, "Error al asignar un frame libre");
                return;
            };
        } else {
            if(asignar_frame_remplazo(tabla_pagina) == 0) {
                log_error(LOGGER_WORKER, "Error al asignar un frame por reemplazo");
                return;
            };
        }
    }
}

int asignar_frame_libre(t_tabla_pagina* tp) {
    for(int i=0; i < list_size(lista_frames); i++) {
        t_frame* frame = list_get(lista_frames, i);
        if(frame->file == NULL && frame->tag == NULL) {
            frame->file = strdup(tp->file);
            frame->tag = strdup(tp->tag);
            frame->ultimo_acceso = time(NULL);
            frame->uso = 1;
            frame->modificado = 0;

            t_entrada_tabla_pag* entrada = malloc(sizeof(t_entrada_tabla_pag));
            entrada->nro_pagina = tp->ultima_pagina + 1;
            entrada->nro_frame = i;
            tp->ultima_pagina++; ;
            list_add(tp->paginas, entrada);
            frames_desponibles--;

            log_info(LOGGER_WORKER, GREEN "Query <%d>: Se asigna el Marco: <%d> a la Página: <%d> perteneciente al - File: <%s> - Tag: <%s>", query_ejecutandose, i, list_size(tp->paginas)-1, tp->file, tp->tag);
            return 1;
        }
    }
}

int asignar_frame_remplazo(t_tabla_pagina* tp) {
    int victima = -1;
    if (strcmp(ALGORITMO_REEMPLAZO, "LRU") == 0) {
        victima = obtener_indice_lru();
    } else if (strcmp(ALGORITMO_REEMPLAZO, "CLOCK-M") == 0) {
        victima = obtener_indice_clock_m();
    } else {
        log_error(LOGGER_WORKER, "Tipo de reemplazo de PAGINA CACHE no soportado: %s", ALGORITMO_REEMPLAZO);
        return 0;
    }

    t_frame* frame_victima = list_get(lista_frames, victima);
    if(frame_victima->modificado == 1) {
        // escribir en storage
    }

    int nro_pag = liberar_en_tabla_pagina(frame_victima->file, frame_victima->tag, victima);
    if(nro_pag == -1) {
        log_warning(LOGGER_WORKER, "No se encontro la pagina <%s:%s>/<%d> en su tabla de paginas", frame_victima->file, frame_victima->tag, victima);
        return 0;
    }
    log_info(LOGGER_WORKER, GREEN "## Query <%d>: Se reemplaza la página <%s:%s>/<%d> por la <%s:%s><%d>", query_ejecutandose, frame_victima->file, frame_victima->tag, nro_pag, tp->file, tp->tag, list_size(tp->paginas)-1);

    free(frame_victima->file);
    free(frame_victima->tag);

    frame_victima->file = strdup(tp->file);
    frame_victima->tag = strdup(tp->tag);
    frame_victima->ultimo_acceso = time(NULL);
    frame_victima->uso = 1;
    frame_victima->modificado = 0;

    t_entrada_tabla_pag* nueva_entrada = malloc(sizeof(t_entrada_tabla_pag));
    nueva_entrada->nro_pagina = tp->ultima_pagina + 1;
    nueva_entrada->nro_frame = victima;
    tp->ultima_pagina++;

    list_add(tp->paginas, nueva_entrada);
    
    return 1;
}

int obtener_indice_lru() {
    // Actualizado hace mas tiempo = time_t mas chico
    t_frame* entrada_cero = list_get(lista_frames, 0);
    time_t tiempo_mas_viejo = entrada_cero->ultimo_acceso;
    int victima = 0;
    for(int i=1; i < cant_paginas; i++) {
        t_frame* entrada = list_get(lista_frames, i);
        if(tiempo_mas_viejo > entrada->ultimo_acceso) {
            tiempo_mas_viejo = entrada->ultimo_acceso;
            victima = i;
        }
    }
    return victima;
}

int obtener_indice_clock_m(){
    int vueltas = 0;
    while(true) {
        if (posicion_clock == cant_paginas) {
            posicion_clock = 0;
            if(vueltas == 2) {
                vueltas = 0; 
            } else {
                vueltas++;
            }
        }

        t_frame* pag = list_get(lista_frames, posicion_clock);

        if (vueltas == 0) {
            if (pag->bit_uso == 0 && pag->bit_modificado == 0) {
                log_info(LOGGER_WORKER, "CLOCK-M: reemplazo por U=0 M=0 en pos %d", posicion_clock);
                return posicion_clock++;
            }
        } else if (vueltas == 1) {
            if (pag->bit_uso == 0 && pag->bit_modificado == 1) {
                log_info(LOGGER_WORKER, "CLOCK-M: reemplazo por U=0 M=1 en pos %d", posicion_clock);
                return posicion_clock++;
            }
        } else {
            pag->bit_uso = 0;
        }

        posicion_clock++;
    }
}

int liberar_en_tabla_pagina(char* file, char* tag, int frame_remplazado) {
    for(int i=0; i < list_size(lista_tablas_paginas); i++) {
        t_tabla_pagina* tabla = list_get(lista_tablas_paginas, i);
        if(strcmp(tabla->file, file) == 0 && strcmp(tabla->tag, tag) == 0) {
            for(int j=0; j < list_size(tabla->paginas); j++) {
                t_entrada_tabla_pag* entrada = list_get(tabla->paginas, j);
                if(entrada->nro_frame == frame_remplazado) {
                    list_remove(tabla->paginas, j);
                    free(entrada);
                    
                    if(list_size(tabla->paginas) == 0) {
                        // libero tabla de paginas
                        free(tabla->file);
                        free(tabla->tag);
                        list_destroy(tabla->paginas);
                        list_remove(lista_tablas_paginas, i);
                        free(tabla);
                    }
                    return j;
                }
            }
        }
    }
    return -1;
}

void flush(char* file, char* tag) {

}