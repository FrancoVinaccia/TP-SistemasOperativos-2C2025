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
    t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);
    if(tabla == NULL) {
        log_warning(LOGGER_WORKER, "No hay paginas cargadas en memoria para %s:%s", file, tag);
        // Pedir las paginas al modulo storage
        // tabla = ... 
    }

    int size_leido = 0;
    char* buffer = malloc(size + 1);
    memset(buffer, 0, size + 1);

    while(size_leido < size) {
        // 1. Calcular dónde estamos lógicamente
        int direccion_logica_actual = base + size_leido;
        int nro_pagina_actual = floor((double)direccion_logica_actual / TAM_BLOQUE);

        // 2. Encontrar el frame físico
        t_entrada_tabla_pag* entrada = list_get(tabla->paginas, nro_pagina_actual);
        if (entrada == NULL) {
            log_error(LOGGER_WORKER, "Error crítico: No se encontró la entrada de página %d para %s:%s", nro_pagina_actual, file, tag);
            free(buffer);
            return; // Fallo catastrófico
        }
        t_frame* frame = list_get(lista_frames, entrada->nro_frame);
        
        // 3. Calcular la dirección física real en 'memoria_interna'
        void* direccion_fisica_origen;
        if(size_leido == 0) {
            direccion_fisica_origen = memoria_interna + (entrada->nro_frame * TAM_BLOQUE) + base % TAM_BLOQUE;
        } else {
            direccion_fisica_origen = memoria_interna + (entrada->nro_frame * TAM_BLOQUE);
        }

        // 5. Calcular la dirección de *destino* en 'buffer'
        void* direccion_destino = buffer + size_leido;

        // 6. Copiar el fragmento de memoria
        if(size_leido == 0) {
            memcpy(direccion_destino, direccion_fisica_origen, TAM_BLOQUE - base % TAM_BLOQUE);
        } else {
            memcpy(direccion_destino, direccion_fisica_origen, TAM_BLOQUE);
        }

        frame->bit_uso = 1;
        frame->ultimo_acceso = time(NULL);

        log_info(LOGGER_WORKER, "Query <%d>: Acción: <LEER> Dirección Física: %p (Frame %d, Offset %d)", 
                 query_ejecutandose, direccion_fisica_origen, entrada->nro_frame, base % TAM_BLOQUE);
    }

    // enviar_lectura_master(file, tag, buffer);
    free(buffer);
}

void write_mem(char* file, char* tag, int base, char* contenido) {
    t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);
    int ultimo_byte = base + strlen(contenido) - 1;
    int pagina_mas_alta_requerida = floor((double)ultimo_byte / TAM_BLOQUE);
    
    log_warning(LOGGER_WORKER, "FALTA AGREGAR POSIBLE PEDIDO DE PAGINAS A STORAGE");

    if(tabla == NULL) {
        log_warning(LOGGER_WORKER, "No hay paginas cargadas en memoria para %s:%s", file, tag);
        int paginas_necesarias = pagina_mas_alta_requerida + 1;
        tabla = remplazo_paginas(file, tag, paginas_necesarias);
        if(tabla == NULL) return;
    } else if(pagina_mas_alta_requerida > tabla->ultima_pagina) {
        // La tabla existe, pero este write necesita páginas más altas que las que tiene.
        int paginas_adicionales_necesarias = pagina_mas_alta_requerida - tabla->ultima_pagina;
        
        log_info(LOGGER_WORKER, "Tabla para %s:%s existe (última pág: %d), pero se necesitan %d páginas adicionales (hasta la pág %d).", 
                 file, tag, tabla->ultima_pagina, paginas_adicionales_necesarias, pagina_mas_alta_requerida);

        // Agregamos las páginas que faltan, una por una.
        for(int i = 0; i < paginas_adicionales_necesarias; i++) {
            if (agregar_pagina_a_tabla(tabla) == 0) {
                log_error(LOGGER_WORKER, "No se pudo asignar un nuevo frame para %s:%s. Abortando escritura.", file, tag);
                return;
            }
        }
    }

    // tam pagina = 5
    // contenido de 12 caracteres
    // base = 3

    // pagina 0 -> escribis desde el bit 3 => contenido = 10 caracteres
    // pagina 1 -> escribis desde el bit 0

    int size_contenido = strlen(contenido); // O 'size' si lo recibes como parámetro
    int bytes_escritos = 0;
    while(bytes_escritos < size_contenido) {
        // 1. Calcular dónde estamos lógicamente
        int direccion_logica_actual = base + bytes_escritos;
        int nro_pagina_actual = floor((double)direccion_logica_actual / TAM_BLOQUE);

        // 2. Encontrar el frame físico
        // (Asumimos que tu lógica de 'list_get' es correcta: índice == nro_pagina)
        t_entrada_tabla_pag* entrada = list_get(tabla->paginas, nro_pagina_actual);
        if (entrada == NULL) {
            log_error(LOGGER_WORKER, "Error crítico: No se encontró la entrada de página %d para %s:%s", nro_pagina_actual, file, tag);
            return; // Fallo catastrófico
        }
        t_frame* frame = list_get(lista_frames, entrada->nro_frame);
        
        // 3. Calcular la dirección física real en 'memoria_interna'
        void* direccion_fisica_destino;
        if(bytes_escritos == 0) {
            direccion_fisica_destino = memoria_interna + (entrada->nro_frame * TAM_BLOQUE) + base % TAM_BLOQUE;
        } else {
            direccion_fisica_destino = memoria_interna + (entrada->nro_frame * TAM_BLOQUE);
        }

        // 5. Calcular la dirección de *origen* en 'contenido'
        void* direccion_fuente = contenido + bytes_escritos;

        // 6. Copiar el fragmento de memoria
        if(bytes_escritos == 0) {
            memcpy(direccion_fisica_destino, direccion_fuente, TAM_BLOQUE - base % TAM_BLOQUE);
        } else {
            memcpy(direccion_fisica_destino, direccion_fuente, TAM_BLOQUE);
        }

        frame->bit_modificado = 1;
        frame->bit_uso = 1; // Escribir también cuenta como uso
        frame->ultimo_acceso = time(NULL);
        
        // (El log pide "Valor", pero para un write es ambiguo. Loguear los bytes es mejor)
        log_info(LOGGER_WORKER, "Query <%d>: Acción: <ESCRIBIR> Dirección Física: %p (Frame %d, Offset %d)", 
                 query_ejecutandose, direccion_fisica_destino, entrada->nro_frame, base % TAM_BLOQUE);
    

        // 8. Actualizar contadores para el próximo loop
        if(bytes_escritos == 0) {
            bytes_escritos += TAM_BLOQUE - base % TAM_BLOQUE;
        } else {
            bytes_escritos += TAM_BLOQUE;
        } 
    }

    log_info(LOGGER_WORKER, "Escritura completada para %s:%s", file, tag);
  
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

int agregar_pagina_a_tabla(t_tabla_pagina* tp) {
    if(frames_desponibles > 0) {
        if(asignar_frame_libre(tp) == 0) {
            log_error(LOGGER_WORKER, "Error al asignar un frame libre a %s:%s", tp->file, tp->tag);
            return 0;
        }
    } else {
        log_info(LOGGER_WORKER, "No hay frames libres. Buscando víctima por %s...", ALGORITMO_REEMPLAZO);
        if(asignar_frame_remplazo(tp) == 0) {
            log_error(LOGGER_WORKER, "Error al asignar un frame por reemplazo a %s:%s", tp->file, tp->tag);
            return 0;
        }
    }
    return 1;
}

t_tabla_pagina* remplazo_paginas(char* file, char* tag, int paginas_necesarias) {
    t_tabla_pagina* tabla_pagina = malloc(sizeof(t_tabla_pagina));
    tabla_pagina->file = strdup(file);
    tabla_pagina->tag = strdup(tag);
    tabla_pagina->paginas = list_create();
    tabla_pagina->ultima_pagina = -1;

    for(int i=1; i <= paginas_necesarias; i++) {
        if(frames_desponibles > 0) {
            if(asignar_frame_libre(tabla_pagina) == 0) {
                log_error(LOGGER_WORKER, "Error al asignar un frame libre");
                free(tabla_pagina->file);
                free(tabla_pagina->tag);
                list_destroy_and_destroy_elements(tabla_pagina->paginas, free);
                free(tabla_pagina);
                return NULL;
            };
        } else {
            if(asignar_frame_remplazo(tabla_pagina) == 0) {
                log_error(LOGGER_WORKER, "Error al asignar un frame por reemplazo");
                free(tabla_pagina->file);
                free(tabla_pagina->tag);
                list_destroy_and_destroy_elements(tabla_pagina->paginas, free);
                free(tabla_pagina);
                return NULL;
            };
        }
    }

    list_add(lista_tablas_paginas, tabla_pagina);
    return tabla_pagina;
}

int asignar_frame_libre(t_tabla_pagina* tp) {
    for(int i=0; i < list_size(lista_frames); i++) {
        t_frame* frame = list_get(lista_frames, i);
        if(frame->file == NULL && frame->tag == NULL) {
            frame->file = strdup(tp->file);
            frame->tag = strdup(tp->tag);
            frame->ultimo_acceso = time(NULL);
            frame->bit_uso = 1;
            frame->bit_modificado = 0;

            t_entrada_tabla_pag* entrada = malloc(sizeof(t_entrada_tabla_pag));
            entrada->nro_pagina = tp->ultima_pagina + 1;
            entrada->nro_frame = i;
            tp->ultima_pagina++; ;
            list_add(tp->paginas, entrada);
            frames_desponibles--;

            log_info(LOGGER_WORKER, GREEN "Query <%d>: Se asigna el Marco: <%d> a la Página: <%d> perteneciente al - File: <%s> - Tag: <%s>", query_ejecutandose, i, entrada->nro_pagina, tp->file, tp->tag);
            return 1;
        }
    }
    return 0;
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
    if(frame_victima->bit_modificado == 1) {
        flush_frame(frame_victima, frame_victima->nro_pagina, victima);
    }

    int nro_pag = liberar_en_tabla_pagina(frame_victima->file, frame_victima->tag, victima);
    if(nro_pag == -1) {
        log_warning(LOGGER_WORKER, "No se encontro la pagina <%s:%s>/<%d> en su tabla de paginas", frame_victima->file, frame_victima->tag, victima);
        return 0;
    }
    log_info(LOGGER_WORKER, GREEN "## Query <%d>: Se reemplaza la página <%s:%s>/<%d> por la <%s:%s><%d>", query_ejecutandose, frame_victima->file, frame_victima->tag, nro_pag, tp->file, tp->tag, nro_pag);

    free(frame_victima->file);
    free(frame_victima->tag);

    frame_victima->file = strdup(tp->file);
    frame_victima->tag = strdup(tp->tag);
    frame_victima->ultimo_acceso = time(NULL);
    frame_victima->bit_uso = 1;
    frame_victima->bit_modificado = 0;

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
    for(int i=1; i < frames_totales; i++) {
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
        if (posicion_clock == frames_totales) {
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
                    int nro_pag_victima = entrada->nro_pagina; 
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
                    return nro_pag_victima;
                }
            }
        }
    }
    return -1;
}

void flush(char* file, char* tag) {
    log_info(LOGGER_WORKER, "Iniciando FLUSH para <%s:%s>", file, tag);

    t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);

    if (tabla == NULL) {
        log_warning(LOGGER_WORKER, "FLUSH: No se encontraron páginas en memoria para <%s:%s>. Nada que persistir.", file, tag);
        return;
    }

    int paginas_persistidas = 0;
    
    // Iteramos por todas las entradas de esta tabla de páginas
    for (int i = 0; i < list_size(tabla->paginas); i++) {
        t_entrada_tabla_pag* entrada = list_get(tabla->paginas, i);
        t_frame* frame = list_get(lista_frames, entrada->nro_frame);

        // Si el frame está marcado como modificado, lo flusheamos
        if (frame->bit_modificado == 1) {
            flush_frame(frame, entrada->nro_pagina, entrada->nro_frame);
            paginas_persistidas++;
        }
    }

    log_info(LOGGER_WORKER, "FLUSH completado para <%s:%s>. Se persistieron %d páginas.", file, tag, paginas_persistidas);
}

void flush_frame(t_frame* frame, int nro_pagina, int nro_frame) {
    void* direccion_frame = memoria_interna + (nro_frame * TAM_BLOQUE);

    char* buffer = malloc(TAM_BLOQUE);
    memcpy(buffer, direccion_frame, TAM_BLOQUE);

    frame->bit_modificado = 0;

    enviar_pagina_storage(frame->file, frame->tag, nro_pagina, buffer);
}