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

int read_mem(char* file, char* tag, int base, int size) {
    char* buffer_resultado = malloc(size + 1);
    memset(buffer_resultado, 0, size + 1);
    int bytes_leidos = 0;

    log_info(LOGGER_WORKER, "Iniciando READ para %s:%s en base %d, size %d", file, tag, base, size);

    while (bytes_leidos < size) {
        int direccion_logica_actual = base + bytes_leidos;
        int nro_pagina_actual = floor((double)direccion_logica_actual / TAM_BLOQUE);
        int offset_en_pagina = direccion_logica_actual % TAM_BLOQUE;

        // 1. Traducir dirección (maneja Page Faults internamente)
        int nro_frame = traducir_direccion(file, tag, nro_pagina_actual);
        if (nro_frame == -1) {
            log_error(LOGGER_WORKER, "Error fatal al traducir dirección para READ. Abortando.");
            free(buffer_resultado);
            return 0; 
        }

        // 2. Simular Retardo de Acceso a Memoria
        log_info(LOGGER_WORKER, "Accediendo a memoria (Frame %d). Esperando %d ms...", nro_frame, RETARDO_MEMORIA);
        usleep(RETARDO_MEMORIA * 1000);

        // 3. Calcular bytes a leer en esta iteración
        int bytes_disponibles_en_pagina = TAM_BLOQUE - offset_en_pagina;
        int bytes_restantes_por_leer = size - bytes_leidos;
        int bytes_a_leer_ahora = (bytes_disponibles_en_pagina < bytes_restantes_por_leer) 
                                 ? bytes_disponibles_en_pagina 
                                 : bytes_restantes_por_leer;

        // 4. Ejecutar Lectura
        void* direccion_fisica_origen = memoria_interna + (nro_frame * TAM_BLOQUE) + offset_en_pagina;
        void* direccion_destino_buffer = buffer_resultado + bytes_leidos;
        
        memcpy(direccion_destino_buffer, direccion_fisica_origen, bytes_a_leer_ahora);

        // 5. Actualizar metadatos del frame (LRU / CLOCK)
        t_frame* frame = list_get(lista_frames, nro_frame);
        frame->bit_uso = 1;
        frame->ultimo_acceso = time(NULL);

        log_info(LOGGER_WORKER, GREEN "Query <%d>: Acción: <LEER> Dirección Física: %p (Frame %d, Offset %d) - %d bytes leídos", 
                 query_ejecutandose, direccion_fisica_origen, nro_frame, offset_en_pagina, bytes_a_leer_ahora);
        
        bytes_leidos += bytes_a_leer_ahora;
    }

    // 6. Enviar resultado al Master (según consigna)
    enviar_lectura_master(query_ejecutandose, file, tag, buffer_resultado);
    log_info(LOGGER_WORKER, "READ completado para %s:%s. Enviando %d bytes a Master.", file, tag, size);
    free(buffer_resultado);
    return 1;
}

int write_mem(char* file, char* tag, int base, char* contenido) {
    int size_contenido = strlen(contenido);
    int bytes_escritos = 0;

    log_info(LOGGER_WORKER, MAGENTA "Iniciando WRITE para %s:%s en base %d, contenido %s, tamanio %d", file, tag, base, contenido, size_contenido);

    while (bytes_escritos < size_contenido) {
        int direccion_logica_actual = base + bytes_escritos;
        int nro_pagina_actual = floor((double)direccion_logica_actual / TAM_BLOQUE);
        int offset_en_pagina = direccion_logica_actual % TAM_BLOQUE;

        // 1. Traducir dirección (maneja Page Faults internamente)
        int nro_frame = traducir_direccion(file, tag, nro_pagina_actual);
        if (nro_frame == -1) {
            log_error(LOGGER_WORKER, "Error fatal al traducir dirección para WRITE. Abortando.");
            return 0;
        }

        // 2. Simular Retardo de Acceso a Memoria
        usleep(RETARDO_MEMORIA * 1000);

        // 3. Calcular bytes a escribir en esta iteración
        int bytes_disponibles_en_pagina = TAM_BLOQUE - offset_en_pagina;
        int bytes_restantes_por_escribir = size_contenido - bytes_escritos;
        int bytes_a_escribir_ahora = (bytes_disponibles_en_pagina < bytes_restantes_por_escribir)
                                     ? bytes_disponibles_en_pagina
                                     : bytes_restantes_por_escribir;

        // 4. Ejecutar Escritura
        void* direccion_fisica_destino = memoria_interna + (nro_frame * TAM_BLOQUE) + offset_en_pagina;
        void* direccion_fuente_contenido = contenido + bytes_escritos;

        memcpy(direccion_fisica_destino, direccion_fuente_contenido, bytes_a_escribir_ahora);

        // 5. Actualizar metadatos del frame (LRU / CLOCK)
        t_frame* frame = list_get(lista_frames, nro_frame);
        frame->bit_uso = 1;
        frame->bit_modificado = 1; // <- Marcado como "dirty"
        frame->ultimo_acceso = time(NULL);

        log_info(LOGGER_WORKER, GREEN "Query <%d>: Acción: <ESCRIBIR> Dirección Física: %p (Frame %d, Offset %d) - Valor: %.*s", 
                 query_ejecutandose, direccion_fisica_destino, nro_frame, offset_en_pagina, bytes_a_escribir_ahora, (char*)direccion_fuente_contenido);
        
        bytes_escritos += bytes_a_escribir_ahora;
    }
    log_info(LOGGER_WORKER, "WRITE completado para %s:%s.", file, tag);
    return 1;
}


int flush(char* file, char* tag) {
    log_info(LOGGER_WORKER, "Iniciando FLUSH para <%s:%s>", file, tag);
    t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);

    if (tabla == NULL) {
        log_warning(LOGGER_WORKER, "FLUSH: No se encontraron páginas en memoria para <%s:%s>. Nada que persistir.", file, tag);
        return 0;
    }

    int paginas_persistidas = 0;
    
    // Iteramos por todas las entradas de esta tabla de páginas
    for (int i = 0; i < list_size(tabla->paginas); i++) {
        t_entrada_tabla_pag* entrada = list_get(tabla->paginas, i);
        t_frame* frame = list_get(lista_frames, entrada->nro_frame);

        if (frame->bit_modificado == 1) {
            log_info(LOGGER_WORKER, "FLUSH: Página %d (Frame %d) está dirty. Persistiendo...", entrada->nro_pagina, entrada->nro_frame);
            flush_frame(frame, entrada->nro_pagina, entrada->nro_frame);
            paginas_persistidas++;
        }
    }

    log_info(LOGGER_WORKER, "FLUSH completado para <%s:%s>. Se persistieron %d páginas.", file, tag, paginas_persistidas);
    return paginas_persistidas;
}


// --- Funciones Estáticas (Internas) ---

/**
 * @brief Es el núcleo de la MMU. Convierte una dirección lógica (File:Tag, nro_pagina) 
 * en una dirección física (nro_frame).
 * Si la página no está en memoria (Page Fault), llama a manejar_page_fault.
 * @return El nro_frame físico. -1 en caso de error fatal.
 */
int traducir_direccion(char* file, char* tag, int nro_pagina) {
    t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);

    // 1. Si la tabla no existe, la creamos
    if (tabla == NULL) {
        log_warning(LOGGER_WORKER, "No existe tabla de páginas para %s:%s. Creando...", file, tag);
        tabla = malloc(sizeof(t_tabla_pagina));
        tabla->file = strdup(file);
        tabla->tag = strdup(tag);
        tabla->paginas = list_create();
        tabla->ultima_pagina = -1; // Se actualizará al cargar la primera página
        list_add(lista_tablas_paginas, tabla);
    }

    // 2. Buscar la entrada de página en la tabla
    t_entrada_tabla_pag* entrada = NULL;
    for (int i = 0; i < list_size(tabla->paginas); i++) {
        t_entrada_tabla_pag* e = list_get(tabla->paginas, i);
        if (e->nro_pagina == nro_pagina) {
            entrada = e;
            break;
        }
    }

    log_info(LOGGER_WORKER, "& ===================================");
    for(int i=0; i < 3; i++) {
        t_frame* f = list_get(lista_frames, i);

        log_info(LOGGER_WORKER, "& Marco <%d>, Uso <%d>, Modif <%d>", i, f->bit_uso, f->bit_modificado);
    }
    log_info(LOGGER_WORKER, "& Posicion Clock <%d>", posicion_clock);

    // 3. Si la entrada no existe (Page Fault)
    if (entrada == NULL) {
        log_info(LOGGER_WORKER, GREEN "Query <%d>: - Memoria_Miss - File: <%s> - Tag: <%s> - Pagina: <%d>", 
                 query_ejecutandose, file, tag, nro_pagina);
        
        return manejar_page_fault(tabla, nro_pagina); // Devuelve el nuevo nro_frame
    }

    // 4. Si la entrada existe (Page Hit)
    log_info(LOGGER_WORKER, GREEN "Query <%d>: - Memoria_Hit - File: <%s> - Tag: <%s> - Pagina: <%d> - Marco: <%d>",
                             query_ejecutandose, file, tag, nro_pagina, entrada->nro_frame);
    
    return entrada->nro_frame;
}

/**
 * @brief Maneja la lógica de un Page Fault.
 * 1. Obtiene un frame (libre o por reemplazo).
 * 2. Pide la página a Storage (sincrónico).
 * 3. Carga los datos en memoria_interna.
 * 4. Actualiza las estructuras (t_frame, t_entrada_tabla_pag).
 * @return El nro_frame asignado. -1 en caso de error.
 */
int manejar_page_fault(t_tabla_pagina* tabla, int nro_pagina) {
    // 1. Obtener un frame (libre o por reemplazo)
    int nro_frame_asignado = obtener_frame_disponible(tabla, nro_pagina);
    if (nro_frame_asignado == -1) {
        log_error(LOGGER_WORKER, "No se pudo obtener un frame disponible. Abortando Page Fault.");
        return -1;
    }
    
    log_info(LOGGER_WORKER, GREEN "Query <%d>: Se asigna el Marco: <%d> a la Página: <%d> perteneciente al - File: <%s> - Tag: <%s>", query_ejecutandose, nro_frame_asignado, nro_pagina, tabla->file, tabla->tag);


    // 2. Pedir el contenido de la página a Storage (sincrónico)
    log_warning(LOGGER_WORKER, "Pidiendo a Storage página %d de %s:%s...", nro_pagina, tabla->file, tabla->tag);
    pedir_pagina_storage(tabla->file, tabla->tag, nro_pagina);

    // 3. Copiar los datos recibidos al frame
    void* direccion_fisica_frame = memoria_interna + (nro_frame_asignado * TAM_BLOQUE);
    
    sem_wait(&sem_respuesta);
    memcpy(direccion_fisica_frame, respuesta_contenido, TAM_BLOQUE);
    if(strcmp(respuesta_contenido, "FUERA_DEL_LIMITE") == 0) {
        log_error(LOGGER_WORKER, "Error: Página fuera de límite. Abortando Page Fault.");
        free(respuesta_contenido);
        return -1; // Error crítico
    }
    log_warning(LOGGER_WORKER, "Storage respondió con %s. Copiando datos al frame %d", respuesta_contenido, nro_frame_asignado);
    free(respuesta_contenido);


    // 4. Crear y agregar la nueva entrada a la tabla de páginas
    t_entrada_tabla_pag* nueva_entrada = malloc(sizeof(t_entrada_tabla_pag));
    nueva_entrada->nro_pagina = nro_pagina;
    nueva_entrada->nro_frame = nro_frame_asignado;
    list_add(tabla->paginas, nueva_entrada);
    
    if(nro_pagina > tabla->ultima_pagina) {
        tabla->ultima_pagina = nro_pagina;
    }

    // 5. Actualizar el frame
    t_frame* frame = list_get(lista_frames, nro_frame_asignado);
    frame->file = strdup(tabla->file);
    frame->tag = strdup(tabla->tag);
    frame->ultimo_acceso = time(NULL);
    frame->bit_uso = 1;       // Recién cargado, se marca como usado
    frame->bit_modificado = 0; // Recién cargado, está limpio

    log_info(LOGGER_WORKER, GREEN "Query <%d>: Memoria Add - File: <%s> - Tag: <%s> Pagina: <%d> Marco: <%d>", 
             query_ejecutandose, tabla->file, tabla->tag, nro_pagina, nro_frame_asignado);

    return nro_frame_asignado;
}


/**
 * @brief Busca un frame libre. Si no hay, llama a ejecutar_reemplazo.
 * @return El nro_frame disponible. -1 en error.
 */
int obtener_frame_disponible(t_tabla_pagina* tabla, int nro_pagina) {
    if (frames_desponibles > 0) {
        // Encontrar el primer frame libre
        for (int i = 0; i < frames_totales; i++) {
            t_frame* frame = list_get(lista_frames, i);
            if (frame->file == NULL) { // NULL indica que está libre
                log_warning(LOGGER_WORKER, "Asignando frame libre %d", i);
                frames_desponibles--;
                
                posicion_clock = (i + 1) % frames_totales; 
                
                return i; // Retorna el nro_frame libre
            }
        }
        log_error(LOGGER_WORKER, "Inconsistencia: frames_desponibles > 0 pero no se encontró frame libre.");
        frames_desponibles = 0; // Corregir estado
    }

    // No hay frames libres, ejecutar reemplazo
    log_info(LOGGER_WORKER, "No hay frames libres. Buscando víctima por %s...", ALGORITMO_REEMPLAZO);
    return ejecutar_reemplazo(tabla, nro_pagina);
}

/**
 * @brief Ejecuta el algoritmo de reemplazo (LRU o CLOCK-M).
 * 1. Encuentra una víctima.
 * 2. (FIX CRÍTICO) Encuentra la (tabla, entrada) de la víctima.
 * 3. Si está "dirty" (modificada), la flushea a Storage (sincrónico).
 * 4. Libera la entrada de la tabla de páginas de la víctima.
 * 5. Limpia el frame.
 * @return El nro_frame de la víctima (ahora libre). -1 en error.
 */
int ejecutar_reemplazo(t_tabla_pagina* tabla, int nro_pagina) {
    int victima_frame_idx = -1;
    if (strcmp(ALGORITMO_REEMPLAZO, "LRU") == 0) {
        victima_frame_idx = obtener_indice_lru();
    } else if (strcmp(ALGORITMO_REEMPLAZO, "CLOCK-M") == 0) {
        victima_frame_idx = obtener_indice_clock_m();
    } else {
        log_error(LOGGER_WORKER, "Algoritmo de reemplazo no soportado: %s", ALGORITMO_REEMPLAZO);
        return -1; // Error
    }

    t_frame* frame_victima = list_get(lista_frames, victima_frame_idx);

    // (FIX CRÍTICO) Encontrar la pág. de la víctima para poder flushear
    t_tabla_pagina* tabla_victima = NULL;
    t_entrada_tabla_pag* entrada_victima = NULL;
    if (!buscar_tabla_y_entrada_por_frame(victima_frame_idx, &tabla_victima, &entrada_victima)) {
        log_error(LOGGER_WORKER, "Error crítico: Frame %d (víctima) no encontrado en ninguna tabla de páginas.", victima_frame_idx);
        return -1;
    }

    int nro_pag_victima = entrada_victima->nro_pagina;
    log_info(LOGGER_WORKER, GREEN "## Query <%d>: Víctima seleccionada: Frame %d (Página <%s:%s>/<%d>)", 
             query_ejecutandose, victima_frame_idx, frame_victima->file, frame_victima->tag, nro_pag_victima);

    log_info(LOGGER_WORKER, GREEN "## Query <%d>: Se reemplaza la página <%s:%s>/<%d> por la <%s:%s><%d>",
            query_ejecutandose, frame_victima->file, frame_victima->tag, nro_pag_victima, tabla->file, tabla->tag, nro_pagina);


    // Si la víctima está modificada, flushear a Storage (SINC)
    if (frame_victima->bit_modificado == 1) {
        log_info(LOGGER_WORKER, "Frame %d (página %d) está dirty. Flusheando a Storage...", 
                 victima_frame_idx, nro_pag_victima);
        
        pthread_mutex_lock(&mutex_persistencia);
        paginas_a_persistir = 1;
        pthread_mutex_unlock(&mutex_persistencia);
        
        flush_frame(frame_victima, nro_pag_victima, victima_frame_idx);
        sem_wait(&sem_respuesta);
    }

    // Liberar la entrada de la tabla de páginas antigua
    liberar_en_tabla_pagina(frame_victima->file, frame_victima->tag, victima_frame_idx);
    
    // Limpiar el frame
    log_info(LOGGER_WORKER, GREEN "Query <%d>: Se libera el Marco: <%d> perteneciente al File: <%s> Tag: <%s>",
             query_ejecutandose, victima_frame_idx, frame_victima->file, frame_victima->tag);
             
    free(frame_victima->file); frame_victima->file = NULL;
    free(frame_victima->tag); frame_victima->tag = NULL;
    frame_victima->bit_modificado = 0;
    frame_victima->bit_uso = 0;
    frame_victima->ultimo_acceso = 0;

    return victima_frame_idx; // Retorna el nro_frame de la víctima, ahora limpio
}

/**
 * @brief Busca en TODAS las tablas de páginas la entrada que apunta 
 * a un nro_frame específico.
 * (Necesario para el reemplazo).
 * @param nro_frame Frame físico a buscar.
 * @param tabla_encontrada (out) Puntero a la tabla de la víctima.
 * @param entrada_encontrada (out) Puntero a la entrada de la víctima.
 * @return true si se encontró, false si no.
 */
bool buscar_tabla_y_entrada_por_frame(int nro_frame, t_tabla_pagina** tabla_encontrada, t_entrada_tabla_pag** entrada_encontrada) {
    for (int i = 0; i < list_size(lista_tablas_paginas); i++) {
        t_tabla_pagina* tabla = list_get(lista_tablas_paginas, i);
        for (int j = 0; j < list_size(tabla->paginas); j++) {
            t_entrada_tabla_pag* entrada = list_get(tabla->paginas, j);
            if (entrada->nro_frame == nro_frame) {
                *tabla_encontrada = tabla;
                *entrada_encontrada = entrada;
                return true;
            }
        }
    }
    return false; // No debería pasar si el frame está ocupado
}

/**
 * @brief Flushea el contenido de un frame (modificado) a Storage.
 * Esta operación DEBE ser sincrónica.
 */
void flush_frame(t_frame* frame, int nro_pagina, int nro_frame) {
    void* direccion_frame = memoria_interna + (nro_frame * TAM_BLOQUE);

    // Usamos un buffer temporal para no bloquear memoria_interna
    char* buffer_flush = malloc(TAM_BLOQUE);
    memcpy(buffer_flush, direccion_frame, TAM_BLOQUE);

    // Enviar a storage y esperar confirmación (sincrónico)
    enviar_pagina_storage(frame->file, frame->tag, nro_pagina, buffer_flush);
    // enviar_pagina_storage debe hacer sem_wait(&sem_respuesta).
    // com_storage recibirá el OK y hará sem_post.
    
    log_warning(LOGGER_WORKER, "Flush de Frame %d (Pág %d) completado.", nro_frame, nro_pagina);

    frame->bit_modificado = 0; // Marcar como limpio
    free(buffer_flush);
}


/**
 * @brief Busca una tabla de páginas por File y Tag.
 * @return Puntero a la t_tabla_pagina, o NULL si no existe.
 */
t_tabla_pagina* buscar_tabla_paginas(char* file, char* tag) {
    for(int i=0; i < list_size(lista_tablas_paginas); i++) {
        t_tabla_pagina* tabla = list_get(lista_tablas_paginas, i);
        if(strcmp(tabla->file, file) == 0 && strcmp(tabla->tag, tag) == 0) {
            return tabla;
        }
    }
    return NULL;
}

/**
 * @brief Libera una entrada de una tabla de páginas específica.
 * Si la tabla queda vacía, la libera también.
 */
int liberar_en_tabla_pagina(char* file, char* tag, int frame_remplazado) {
    t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);
    if (tabla == NULL) {
        log_warning(LOGGER_WORKER,
                    "Intento de liberar frame %d de tabla %s:%s inexistente.",
                    frame_remplazado, file, tag);
        return -1;
    }

    for (int j = 0; j < list_size(tabla->paginas); j++) {
        t_entrada_tabla_pag* entrada = list_get(tabla->paginas, j);
        if (entrada->nro_frame == frame_remplazado) {
            int nro_pag_victima = entrada->nro_pagina;

            // Saco la entrada de la lista y la libero
            list_remove(tabla->paginas, j);
            free(entrada);

            // Si la tabla quedó sin páginas, solo lo logueo.
            // NO se libera la tabla ni sus strings acá.
            if (list_size(tabla->paginas) == 0) {
                log_warning(LOGGER_WORKER,
                            "Tabla de páginas para %s:%s vacía (sin entradas asociadas).",
                            file, tag);
                tabla->ultima_pagina = -1;   // opcional: marcar como “vacía”
            }

            return nro_pag_victima;
        }
    }

    log_warning(LOGGER_WORKER,
                "No se encontró el frame %d en la tabla %s:%s",
                frame_remplazado, file, tag);
    return -1;
}

/**
 * @brief Algoritmo de reemplazo LRU.
 * @return El índice (nro_frame) de la víctima.
 */
int obtener_indice_lru() {
    // Actualizado hace mas tiempo = time_t mas chico
    time_t tiempo_mas_viejo = -1;
    int victima = -1;

    for(int i=0; i < frames_totales; i++) {
        t_frame* entrada = list_get(lista_frames, i);
        
        // Primera iteración o encontramos uno más viejo
        if (victima == -1 || (entrada->ultimo_acceso < tiempo_mas_viejo)) {
            tiempo_mas_viejo = entrada->ultimo_acceso;
            victima = i;
        }
    }
    return victima;
}
/*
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

        t_frame* frame = list_get(lista_frames, posicion_clock);

        if (vueltas == 0) {
            if (frame->bit_uso == 0 && frame->bit_modificado == 0) {
                log_info(LOGGER_WORKER, "CLOCK-M: reemplazo por U=0 M=0 en pos %d", posicion_clock);
                return posicion_clock++;
            }
        } else if (vueltas == 1) {
            if (frame->bit_uso == 0 && frame->bit_modificado == 1) {
                log_info(LOGGER_WORKER, "CLOCK-M: reemplazo por U=0 M=1 en pos %d", posicion_clock);
                return posicion_clock++;
            }
        } else {
            frame->bit_uso = 0;
        }

        posicion_clock++;
    }
}*/

int obtener_indice_clock_m(){
    int indice_inicio = posicion_clock;
    
    // PASO 1: Buscar (U=0, M=0) - Dejar 'U' intacto
    log_info(LOGGER_WORKER, "CLOCK-M - PASO 1: Buscando (U=0, M=0) sin resetear bits.");
    
    do {
        t_frame* frame = list_get(lista_frames, posicion_clock);
        
        if (frame->bit_uso == 0 && frame->bit_modificado == 0) {
            log_info(LOGGER_WORKER, "CLOCK-M: Reemplazo - Clase (0, 0) encontrada en pos %d", posicion_clock);
            
            int victima_encontrada = posicion_clock;
            posicion_clock = (posicion_clock + 1) % frames_totales; // Avanzar el puntero
            return victima_encontrada;
        }

        posicion_clock = (posicion_clock + 1) % frames_totales;
    } while (posicion_clock != indice_inicio);


    // PASO 2: Buscar (U=0, M=1) - Cambiar U -> 0 si no es la víctima
    log_info(LOGGER_WORKER, "CLOCK-M - PASO 2: Buscando (U=0, M=1) y reseteando U=1 a U=0.");
    
    do {
        t_frame* frame = list_get(lista_frames, posicion_clock);

        if (frame->bit_uso == 0 && frame->bit_modificado == 1) {
            log_info(LOGGER_WORKER, "CLOCK-M: Reemplazo - Clase (0, 1) encontrada en pos %d", posicion_clock);
            
            int victima_encontrada = posicion_clock;
            posicion_clock = (posicion_clock + 1) % frames_totales; // Avanzar el puntero
            return victima_encontrada;
        }
        
        // Si el bit de uso era 1, lo ponemos a 0.
        if (frame->bit_uso == 1) {
             log_info(LOGGER_WORKER, "CLOCK-M: Reset U en pos %d. (Antes U=1)", posicion_clock);
            frame->bit_uso = 0;
        }

        posicion_clock = (posicion_clock + 1) % frames_totales;
    } while (posicion_clock != indice_inicio);


    // PASO 3: Si el paso 2 falla, volver al paso 1
    log_info(LOGGER_WORKER, "CLOCK-M - PASO 3: Volviendo al Paso 1 (Búsqueda forzada).");
    do {
        t_frame* frame = list_get(lista_frames, posicion_clock);
        
        if (frame->bit_uso == 0 && frame->bit_modificado == 0) {
            log_info(LOGGER_WORKER, "CLOCK-M: Reemplazo FORZADO - Clase (0, 0) encontrada en pos %d", posicion_clock);
            
            int victima_encontrada = posicion_clock;
            posicion_clock = (posicion_clock + 1) % frames_totales;
            return victima_encontrada;
        }

        posicion_clock = (posicion_clock + 1) % frames_totales;
    } while (posicion_clock != indice_inicio);

    // PASO 3: Si el paso 3 falla, volver al paso 2
    do {
        t_frame* frame = list_get(lista_frames, posicion_clock);
        
        if (frame->bit_uso == 0 && frame->bit_modificado == 1) {
            log_info(LOGGER_WORKER, "CLOCK-M: Reemplazo FORZADO - Clase (0, 1) encontrada en pos %d", posicion_clock);
            
            int victima_encontrada = posicion_clock;
            posicion_clock = (posicion_clock + 1) % frames_totales;
            return victima_encontrada;
        }

        posicion_clock = (posicion_clock + 1) % frames_totales;
    } while (posicion_clock != indice_inicio);


    log_error(LOGGER_WORKER, "CLOCK-M: Error Lógico - No se encontró víctima después de 2 vueltas forzadas.");
    return -1;
}