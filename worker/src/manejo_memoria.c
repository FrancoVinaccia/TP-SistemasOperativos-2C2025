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
            // TODO: Notificar al ciclo de instrucción que la query debe finalizar
            return; 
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

        log_info(LOGGER_WORKER, "Query <%d>: Acción: <LEER> Dirección Física: %p (Frame %d, Offset %d) - %d bytes leídos", 
                 query_ejecutandose, direccion_fisica_origen, nro_frame, offset_en_pagina, bytes_a_leer_ahora);
        
        bytes_leidos += bytes_a_leer_ahora;
    }

    // 6. Enviar resultado al Master (según consigna)
    enviar_lectura_master(query_ejecutandose, buffer_resultado, size);
    log_info(LOGGER_WORKER, "READ completado para %s:%s. Enviando %d bytes a Master.", file, tag, size);
    free(buffer_resultado);
}

void write_mem(char* file, char* tag, int base, char* contenido) {
    int size_contenido = strlen(contenido);
    int bytes_escritos = 0;

    log_info(LOGGER_WORKER, "Iniciando WRITE para %s:%s en base %d, size %d", file, tag, base, size_contenido);

    while (bytes_escritos < size_contenido) {
        int direccion_logica_actual = base + bytes_escritos;
        int nro_pagina_actual = floor((double)direccion_logica_actual / TAM_BLOQUE);
        int offset_en_pagina = direccion_logica_actual % TAM_BLOQUE;

        // 1. Traducir dirección (maneja Page Faults internamente)
        int nro_frame = traducir_direccion(file, tag, nro_pagina_actual);
        if (nro_frame == -1) {
            log_error(LOGGER_WORKER, "Error fatal al traducir dirección para WRITE. Abortando.");
            // TODO: Notificar al ciclo de instrucción que la query debe finalizar
            return;
        }

        // 2. Simular Retardo de Acceso a Memoria
        log_warning(LOGGER_WORKER, "Accediendo a memoria (Frame %d). Esperando %d ms...", nro_frame, RETARDO_MEMORIA);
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

        log_info(LOGGER_WORKER, "Query <%d>: Acción: <ESCRIBIR> Dirección Física: %p (Frame %d, Offset %d) - %d bytes escritos", 
                 query_ejecutandose, direccion_fisica_destino, nro_frame, offset_en_pagina, bytes_a_escribir_ahora);
        
        bytes_escritos += bytes_a_escribir_ahora;
    }
     log_info(LOGGER_WORKER, "WRITE completado para %s:%s.", file, tag);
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

        if (frame->bit_modificado == 1) {
            log_info(LOGGER_WORKER, "FLUSH: Página %d (Frame %d) está dirty. Persistiendo...", entrada->nro_pagina, entrada->nro_frame);
            flush_frame(frame, entrada->nro_pagina, entrada->nro_frame);
            paginas_persistidas++;
        }
    }

    log_info(LOGGER_WORKER, "FLUSH completado para <%s:%s>. Se persistieron %d páginas.", file, tag, paginas_persistidas);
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

    // 3. Si la entrada no existe (Page Fault)
    if (entrada == NULL) {
        log_info(LOGGER_WORKER, "Query <%d>: Memoria Miss - File: <%s> - Tag: <%s> Pagina: <%d>", 
                 query_ejecutandose, file, tag, nro_pagina);
        
        return manejar_page_fault(tabla, nro_pagina); // Devuelve el nuevo nro_frame
    }

    // 4. Si la entrada existe (Page Hit)
    log_warning(LOGGER_WORKER, "Page Hit: %s:%s Pág %d -> Frame %d", file, tag, nro_pagina, entrada->nro_frame);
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
    int nro_frame_asignado = obtener_frame_disponible();
    if (nro_frame_asignado == -1) {
        log_error(LOGGER_WORKER, "No se pudo obtener un frame disponible. Abortando Page Fault.");
        return -1;
    }

    // 2. Pedir el contenido de la página a Storage (sincrónico)
    log_warning(LOGGER_WORKER, "Pidiendo a Storage página %d de %s:%s...", nro_pagina, tabla->file, tabla->tag);
    pedir_pagina_storage(tabla->file, tabla->tag, nro_pagina);
    log_warning(LOGGER_WORKER, "Storage respondió. Copiando datos al frame %d", nro_frame_asignado);

    // 3. Copiar los datos recibidos al frame
    void* direccion_fisica_frame = memoria_interna + (nro_frame_asignado * TAM_BLOQUE);
    
    sem_wait(&sem_respuesta);
    memcpy(direccion_fisica_frame, respuesta_lectura, TAM_BLOQUE);
    free(respuesta_lectura);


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

    log_info(LOGGER_WORKER, "Query <%d>: Memoria Add - File: <%s> - Tag: <%s> Pagina: <%d> Marco: <%d>", 
             query_ejecutandose, tabla->file, tabla->tag, nro_pagina, nro_frame_asignado);

    return nro_frame_asignado;
}


/**
 * @brief Busca un frame libre. Si no hay, llama a ejecutar_reemplazo.
 * @return El nro_frame disponible. -1 en error.
 */
int obtener_frame_disponible() {
    if (frames_desponibles > 0) {
        // Encontrar el primer frame libre
        for (int i = 0; i < frames_totales; i++) {
            t_frame* frame = list_get(lista_frames, i);
            if (frame->file == NULL) { // NULL indica que está libre
                log_warning(LOGGER_WORKER, "Asignando frame libre %d", i);
                frames_desponibles--;
                return i; // Retorna el nro_frame libre
            }
        }
        log_error(LOGGER_WORKER, "Inconsistencia: frames_desponibles > 0 pero no se encontró frame libre.");
        frames_desponibles = 0; // Corregir estado
    }

    // No hay frames libres, ejecutar reemplazo
    log_info(LOGGER_WORKER, "No hay frames libres. Buscando víctima por %s...", ALGORITMO_REEMPLAZO);
    return ejecutar_reemplazo();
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
int ejecutar_reemplazo() {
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


    // Si la víctima está modificada, flushear a Storage (SINC)
    if (frame_victima->bit_modificado == 1) {
        log_info(LOGGER_WORKER, "Frame %d (página %d) está dirty. Flusheando a Storage...", 
                 victima_frame_idx, nro_pag_victima);
        
        flush_frame(frame_victima, nro_pag_victima, victima_frame_idx);
    }

    // Liberar la entrada de la tabla de páginas antigua
    liberar_en_tabla_pagina(frame_victima->file, frame_victima->tag, victima_frame_idx);
    
    // Limpiar el frame
    log_info(LOGGER_WORKER, "Query <%d>: Se libera el Marco: <%d> perteneciente al File: <%s> Tag: <%s>",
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
    if(tabla == NULL) {
         log_warning(LOGGER_WORKER, "Intento de liberar frame %d de tabla %s:%s inexistente.", frame_remplazado, file, tag);
         return -1;
    }

    for(int j=0; j < list_size(tabla->paginas); j++) {
        t_entrada_tabla_pag* entrada = list_get(tabla->paginas, j);
        if(entrada->nro_frame == frame_remplazado) {
            int nro_pag_victima = entrada->nro_pagina; 
            list_remove(tabla->paginas, j);
            free(entrada);
            
            // Si la tabla de páginas quedó vacía, la eliminamos
            if(list_size(tabla->paginas) == 0) {
                log_warning(LOGGER_WORKER, "Tabla de páginas para %s:%s vacía. Eliminando...", file, tag);
                list_remove_element(lista_tablas_paginas, tabla);
                free(tabla->file);
                free(tabla->tag);
                list_destroy(tabla->paginas);
                free(tabla);
            }
            return nro_pag_victima;
        }
    }
    log_warning(LOGGER_WORKER, "No se encontro el frame %d en la tabla %s:%s", frame_remplazado, file, tag);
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


/**
 * @brief Algoritmo de reemplazo CLOCK-M.
 * @return El índice (nro_frame) de la víctima.
 */
int obtener_indice_clock_m(){
    int vueltas = 0;
    while(true) {
        if (posicion_clock == frames_totales) {
            posicion_clock = 0;
            vueltas++;
        }

        t_frame* pag = list_get(lista_frames, posicion_clock);

        // Vuelta 1: Buscar (0,0)
        if (vueltas == 0) {
            if (pag->bit_uso == 0 && pag->bit_modificado == 0) {
                log_info(LOGGER_WORKER, "CLOCK-M: víctima (0,0) en pos %d", posicion_clock);
                return posicion_clock++;
            }
        } 
        // Vuelta 2: Buscar (0,1), seteando U=0
        else if (vueltas == 1) {
            if (pag->bit_uso == 0 && pag->bit_modificado == 1) {
                log_info(LOGGER_WORKER, "CLOCK-M: víctima (0,1) en pos %d", posicion_clock);
                return posicion_clock++;
            }
            pag->bit_uso = 0; // Seteamos bit de uso en 0
        } 
        // Si dimos 2 vueltas completas (vueltas == 2), 
        // volvemos a empezar desde la Vuelta 1 (vueltas = 0).
        // (El bucle se repite hasta encontrar (0,0) o (0,1))
        else { 
            vueltas = 0;
            continue; // Re-evaluar la pos 0 con la lógica de vueltas=0
        }

        posicion_clock++;
    }
}














// void iniciar_memoria() {
//     memoria_interna = malloc(TAM_MEMORIA);
//     lista_frames = list_create();
//     lista_tablas_paginas = list_create();
//     int cant_frames = TAM_MEMORIA / TAM_BLOQUE;
//     frames_desponibles = cant_frames;
//     frames_totales = cant_frames;

//     for(int i=0; i < cant_frames; i++) {
//         t_frame* frame = malloc(sizeof(t_frame));
//         frame->file = NULL;
//         frame->tag = NULL;

//         frame->ultimo_acceso = 0;
//         frame->bit_uso = 0;
//         frame->bit_modificado = 0;
//         list_add(lista_frames, frame);
//     }

//     log_info(LOGGER_WORKER, "Memoria iniciada con %d bytes y %d frames de %d bytes cada uno", TAM_MEMORIA, cant_frames, TAM_BLOQUE);
// }

// void read_mem(char* file, char* tag, int base, int size) {
//     t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);
//     if(tabla == NULL) {
//         log_warning(LOGGER_WORKER, "No hay paginas cargadas en memoria para %s:%s", file, tag);
//         // Pedir las paginas al modulo storage
//         // tabla = ... 
//     }

//     int size_leido = 0;
//     char* buffer = malloc(size + 1);
//     memset(buffer, 0, size + 1);

//     while(size_leido < size) {
//         // 1. Calcular dónde estamos lógicamente
//         int direccion_logica_actual = base + size_leido;
//         int nro_pagina_actual = floor((double)direccion_logica_actual / TAM_BLOQUE);

//         // 2. Encontrar el frame físico
//         t_entrada_tabla_pag* entrada = list_get(tabla->paginas, nro_pagina_actual);
//         if (entrada == NULL) {
//             log_error(LOGGER_WORKER, "Error crítico: No se encontró la entrada de página %d para %s:%s", nro_pagina_actual, file, tag);
//             free(buffer);
//             return; // Fallo catastrófico
//         }
//         t_frame* frame = list_get(lista_frames, entrada->nro_frame);
        
//         // 3. Calcular la dirección física real en 'memoria_interna'
//         void* direccion_fisica_origen;
//         if(size_leido == 0) {
//             direccion_fisica_origen = memoria_interna + (entrada->nro_frame * TAM_BLOQUE) + base % TAM_BLOQUE;
//         } else {
//             direccion_fisica_origen = memoria_interna + (entrada->nro_frame * TAM_BLOQUE);
//         }

//         // 5. Calcular la dirección de *destino* en 'buffer'
//         void* direccion_destino = buffer + size_leido;

//         // 6. Copiar el fragmento de memoria
//         if(size_leido == 0) {
//             memcpy(direccion_destino, direccion_fisica_origen, TAM_BLOQUE - base % TAM_BLOQUE);
//         } else {
//             memcpy(direccion_destino, direccion_fisica_origen, TAM_BLOQUE);
//         }

//         frame->bit_uso = 1;
//         frame->ultimo_acceso = time(NULL);

//         log_info(LOGGER_WORKER, "Query <%d>: Acción: <LEER> Dirección Física: %p (Frame %d, Offset %d)", 
//                  query_ejecutandose, direccion_fisica_origen, entrada->nro_frame, base % TAM_BLOQUE);
//     }

//     // enviar_lectura_master(file, tag, buffer);
//     free(buffer);
// }

// void write_mem(char* file, char* tag, int base, char* contenido) {
//     t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);
//     int ultimo_byte = base + strlen(contenido) - 1;
//     int pagina_mas_alta_requerida = floor((double)ultimo_byte / TAM_BLOQUE);
    
//     log_warning(LOGGER_WORKER, "FALTA AGREGAR POSIBLE PEDIDO DE PAGINAS A STORAGE");

//     if(tabla == NULL) {
//         log_warning(LOGGER_WORKER, "No hay paginas cargadas en memoria para %s:%s", file, tag);
//         int paginas_necesarias = pagina_mas_alta_requerida + 1;
//         tabla = remplazo_paginas(file, tag, paginas_necesarias);
//         if(tabla == NULL) return;
//     } else if(pagina_mas_alta_requerida > tabla->ultima_pagina) {
//         // La tabla existe, pero este write necesita páginas más altas que las que tiene.
//         int paginas_adicionales_necesarias = pagina_mas_alta_requerida - tabla->ultima_pagina;
        
//         log_info(LOGGER_WORKER, "Tabla para %s:%s existe (última pág: %d), pero se necesitan %d páginas adicionales (hasta la pág %d).", 
//                  file, tag, tabla->ultima_pagina, paginas_adicionales_necesarias, pagina_mas_alta_requerida);

//         // Agregamos las páginas que faltan, una por una.
//         for(int i = 0; i < paginas_adicionales_necesarias; i++) {
//             if (agregar_pagina_a_tabla(tabla) == 0) {
//                 log_error(LOGGER_WORKER, "No se pudo asignar un nuevo frame para %s:%s. Abortando escritura.", file, tag);
//                 return;
//             }
//         }
//     }

//     // tam pagina = 5
//     // contenido de 12 caracteres
//     // base = 3

//     // pagina 0 -> escribis desde el bit 3 => contenido = 10 caracteres
//     // pagina 1 -> escribis desde el bit 0

//     int size_contenido = strlen(contenido); // O 'size' si lo recibes como parámetro
//     int bytes_escritos = 0;
//     while(bytes_escritos < size_contenido) {
//         // 1. Calcular dónde estamos lógicamente
//         int direccion_logica_actual = base + bytes_escritos;
//         int nro_pagina_actual = floor((double)direccion_logica_actual / TAM_BLOQUE);

//         // 2. Encontrar el frame físico
//         // (Asumimos que tu lógica de 'list_get' es correcta: índice == nro_pagina)
//         t_entrada_tabla_pag* entrada = list_get(tabla->paginas, nro_pagina_actual);
//         if (entrada == NULL) {
//             log_error(LOGGER_WORKER, "Error crítico: No se encontró la entrada de página %d para %s:%s", nro_pagina_actual, file, tag);
//             return; // Fallo catastrófico
//         }
//         t_frame* frame = list_get(lista_frames, entrada->nro_frame);
        
//         // 3. Calcular la dirección física real en 'memoria_interna'
//         void* direccion_fisica_destino;
//         if(bytes_escritos == 0) {
//             direccion_fisica_destino = memoria_interna + (entrada->nro_frame * TAM_BLOQUE) + base % TAM_BLOQUE;
//         } else {
//             direccion_fisica_destino = memoria_interna + (entrada->nro_frame * TAM_BLOQUE);
//         }

//         // 5. Calcular la dirección de *origen* en 'contenido'
//         void* direccion_fuente = contenido + bytes_escritos;

//         // 6. Copiar el fragmento de memoria
//         if(bytes_escritos == 0) {
//             memcpy(direccion_fisica_destino, direccion_fuente, TAM_BLOQUE - base % TAM_BLOQUE);
//         } else {
//             memcpy(direccion_fisica_destino, direccion_fuente, TAM_BLOQUE);
//         }

//         frame->bit_modificado = 1;
//         frame->bit_uso = 1; // Escribir también cuenta como uso
//         frame->ultimo_acceso = time(NULL);
        
//         // (El log pide "Valor", pero para un write es ambiguo. Loguear los bytes es mejor)
//         log_info(LOGGER_WORKER, "Query <%d>: Acción: <ESCRIBIR> Dirección Física: %p (Frame %d, Offset %d)", 
//                  query_ejecutandose, direccion_fisica_destino, entrada->nro_frame, base % TAM_BLOQUE);
    

//         // 8. Actualizar contadores para el próximo loop
//         if(bytes_escritos == 0) {
//             bytes_escritos += TAM_BLOQUE - base % TAM_BLOQUE;
//         } else {
//             bytes_escritos += TAM_BLOQUE;
//         } 
//     }

//     log_info(LOGGER_WORKER, "Escritura completada para %s:%s", file, tag);
  
// }

// t_tabla_pagina* buscar_tabla_paginas(char* file, char* tag) {
//     for(int i=0; i < list_size(lista_tablas_paginas); i++) {
//         t_tabla_pagina* tabla = list_get(lista_tablas_paginas, i);
//         if(strcmp(tabla->file, file) == 0 && strcmp(tabla->tag, tag) == 0) {
//             return tabla;
//         }
//     }
//     return NULL;
// }

// int agregar_pagina_a_tabla(t_tabla_pagina* tp) {
//     if(frames_desponibles > 0) {
//         if(asignar_frame_libre(tp) == 0) {
//             log_error(LOGGER_WORKER, "Error al asignar un frame libre a %s:%s", tp->file, tp->tag);
//             return 0;
//         }
//     } else {
//         log_info(LOGGER_WORKER, "No hay frames libres. Buscando víctima por %s...", ALGORITMO_REEMPLAZO);
//         if(asignar_frame_remplazo(tp) == 0) {
//             log_error(LOGGER_WORKER, "Error al asignar un frame por reemplazo a %s:%s", tp->file, tp->tag);
//             return 0;
//         }
//     }
//     return 1;
// }

// t_tabla_pagina* remplazo_paginas(char* file, char* tag, int paginas_necesarias) {
//     t_tabla_pagina* tabla_pagina = malloc(sizeof(t_tabla_pagina));
//     tabla_pagina->file = strdup(file);
//     tabla_pagina->tag = strdup(tag);
//     tabla_pagina->paginas = list_create();
//     tabla_pagina->ultima_pagina = -1;

//     for(int i=1; i <= paginas_necesarias; i++) {
//         if(frames_desponibles > 0) {
//             if(asignar_frame_libre(tabla_pagina) == 0) {
//                 log_error(LOGGER_WORKER, "Error al asignar un frame libre");
//                 free(tabla_pagina->file);
//                 free(tabla_pagina->tag);
//                 list_destroy_and_destroy_elements(tabla_pagina->paginas, free);
//                 free(tabla_pagina);
//                 return NULL;
//             };
//         } else {
//             if(asignar_frame_remplazo(tabla_pagina) == 0) {
//                 log_error(LOGGER_WORKER, "Error al asignar un frame por reemplazo");
//                 free(tabla_pagina->file);
//                 free(tabla_pagina->tag);
//                 list_destroy_and_destroy_elements(tabla_pagina->paginas, free);
//                 free(tabla_pagina);
//                 return NULL;
//             };
//         }
//     }

//     list_add(lista_tablas_paginas, tabla_pagina);
//     return tabla_pagina;
// }

// int asignar_frame_libre(t_tabla_pagina* tp) {
//     for(int i=0; i < list_size(lista_frames); i++) {
//         t_frame* frame = list_get(lista_frames, i);
//         if(frame->file == NULL && frame->tag == NULL) {
//             frame->file = strdup(tp->file);
//             frame->tag = strdup(tp->tag);
//             frame->ultimo_acceso = time(NULL);
//             frame->bit_uso = 1;
//             frame->bit_modificado = 0;

//             t_entrada_tabla_pag* entrada = malloc(sizeof(t_entrada_tabla_pag));
//             entrada->nro_pagina = tp->ultima_pagina + 1;
//             entrada->nro_frame = i;
//             tp->ultima_pagina++; ;
//             list_add(tp->paginas, entrada);
//             frames_desponibles--;

//             log_info(LOGGER_WORKER, GREEN "Query <%d>: Se asigna el Marco: <%d> a la Página: <%d> perteneciente al - File: <%s> - Tag: <%s>", query_ejecutandose, i, entrada->nro_pagina, tp->file, tp->tag);
//             return 1;
//         }
//     }
//     return 0;
// }

// int asignar_frame_remplazo(t_tabla_pagina* tp) {
//     int victima = -1;
//     if (strcmp(ALGORITMO_REEMPLAZO, "LRU") == 0) {
//         victima = obtener_indice_lru();
//     } else if (strcmp(ALGORITMO_REEMPLAZO, "CLOCK-M") == 0) {
//         victima = obtener_indice_clock_m();
//     } else {
//         log_error(LOGGER_WORKER, "Tipo de reemplazo de PAGINA CACHE no soportado: %s", ALGORITMO_REEMPLAZO);
//         return 0;
//     }

//     t_frame* frame_victima = list_get(lista_frames, victima);
//     if(frame_victima->bit_modificado == 1) {
//         flush_frame(frame_victima, frame_victima->nro_pagina, victima);
//     }

//     int nro_pag = liberar_en_tabla_pagina(frame_victima->file, frame_victima->tag, victima);
//     if(nro_pag == -1) {
//         log_warning(LOGGER_WORKER, "No se encontro la pagina <%s:%s>/<%d> en su tabla de paginas", frame_victima->file, frame_victima->tag, victima);
//         return 0;
//     }
//     log_info(LOGGER_WORKER, GREEN "## Query <%d>: Se reemplaza la página <%s:%s>/<%d> por la <%s:%s><%d>", query_ejecutandose, frame_victima->file, frame_victima->tag, nro_pag, tp->file, tp->tag, nro_pag);

//     free(frame_victima->file);
//     free(frame_victima->tag);

//     frame_victima->file = strdup(tp->file);
//     frame_victima->tag = strdup(tp->tag);
//     frame_victima->ultimo_acceso = time(NULL);
//     frame_victima->bit_uso = 1;
//     frame_victima->bit_modificado = 0;

//     t_entrada_tabla_pag* nueva_entrada = malloc(sizeof(t_entrada_tabla_pag));
//     nueva_entrada->nro_pagina = tp->ultima_pagina + 1;
//     nueva_entrada->nro_frame = victima;
//     tp->ultima_pagina++;

//     list_add(tp->paginas, nueva_entrada);
    
//     return 1;
// }

// int obtener_indice_lru() {
//     // Actualizado hace mas tiempo = time_t mas chico
//     t_frame* entrada_cero = list_get(lista_frames, 0);
//     time_t tiempo_mas_viejo = entrada_cero->ultimo_acceso;
//     int victima = 0;
//     for(int i=1; i < frames_totales; i++) {
//         t_frame* entrada = list_get(lista_frames, i);
//         if(tiempo_mas_viejo > entrada->ultimo_acceso) {
//             tiempo_mas_viejo = entrada->ultimo_acceso;
//             victima = i;
//         }
//     }
//     return victima;
// }

// int obtener_indice_clock_m(){
//     int vueltas = 0;
//     while(true) {
//         if (posicion_clock == frames_totales) {
//             posicion_clock = 0;
//             if(vueltas == 2) {
//                 vueltas = 0; 
//             } else {
//                 vueltas++;
//             }
//         }

//         t_frame* pag = list_get(lista_frames, posicion_clock);

//         if (vueltas == 0) {
//             if (pag->bit_uso == 0 && pag->bit_modificado == 0) {
//                 log_info(LOGGER_WORKER, "CLOCK-M: reemplazo por U=0 M=0 en pos %d", posicion_clock);
//                 return posicion_clock++;
//             }
//         } else if (vueltas == 1) {
//             if (pag->bit_uso == 0 && pag->bit_modificado == 1) {
//                 log_info(LOGGER_WORKER, "CLOCK-M: reemplazo por U=0 M=1 en pos %d", posicion_clock);
//                 return posicion_clock++;
//             }
//         } else {
//             pag->bit_uso = 0;
//         }

//         posicion_clock++;
//     }
// }

// int liberar_en_tabla_pagina(char* file, char* tag, int frame_remplazado) {
//     for(int i=0; i < list_size(lista_tablas_paginas); i++) {
//         t_tabla_pagina* tabla = list_get(lista_tablas_paginas, i);
//         if(strcmp(tabla->file, file) == 0 && strcmp(tabla->tag, tag) == 0) {
//             for(int j=0; j < list_size(tabla->paginas); j++) {
//                 t_entrada_tabla_pag* entrada = list_get(tabla->paginas, j);
//                 if(entrada->nro_frame == frame_remplazado) {
//                     int nro_pag_victima = entrada->nro_pagina; 
//                     list_remove(tabla->paginas, j);
//                     free(entrada);
                    
//                     if(list_size(tabla->paginas) == 0) {
//                         // libero tabla de paginas
//                         free(tabla->file);
//                         free(tabla->tag);
//                         list_destroy(tabla->paginas);
//                         list_remove(lista_tablas_paginas, i);
//                         free(tabla);
//                     }
//                     return nro_pag_victima;
//                 }
//             }
//         }
//     }
//     return -1;
// }

// void flush(char* file, char* tag) {
//     log_info(LOGGER_WORKER, "Iniciando FLUSH para <%s:%s>", file, tag);

//     t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);

//     if (tabla == NULL) {
//         log_warning(LOGGER_WORKER, "FLUSH: No se encontraron páginas en memoria para <%s:%s>. Nada que persistir.", file, tag);
//         return;
//     }

//     int paginas_persistidas = 0;
    
//     // Iteramos por todas las entradas de esta tabla de páginas
//     for (int i = 0; i < list_size(tabla->paginas); i++) {
//         t_entrada_tabla_pag* entrada = list_get(tabla->paginas, i);
//         t_frame* frame = list_get(lista_frames, entrada->nro_frame);

//         // Si el frame está marcado como modificado, lo flusheamos
//         if (frame->bit_modificado == 1) {
//             flush_frame(frame, entrada->nro_pagina, entrada->nro_frame);
//             paginas_persistidas++;
//         }
//     }

//     log_info(LOGGER_WORKER, "FLUSH completado para <%s:%s>. Se persistieron %d páginas.", file, tag, paginas_persistidas);
// }

// void flush_frame(t_frame* frame, int nro_pagina, int nro_frame) {
//     void* direccion_frame = memoria_interna + (nro_frame * TAM_BLOQUE);

//     char* buffer = malloc(TAM_BLOQUE);
//     memcpy(buffer, direccion_frame, TAM_BLOQUE);

//     frame->bit_modificado = 0;

//     enviar_pagina_storage(frame->file, frame->tag, nro_pagina, buffer);
// }

// // NUEVA FUNCIÓN: Resuelve un Page Fault.
// // Asume que nro_frame_victima ya fue flusheado si estaba dirty.
// void manejar_page_fault(t_tabla_pagina* tabla, int nro_pagina, int nro_frame) {
//     log_info(LOGGER_WORKER, "Query <%d>: Memoria Miss - File: <%s> - Tag: <%s> Pagina: <%d>", 
//              query_ejecutandose, tabla->file, tabla->tag, nro_pagina);

//     // 1. Pedir el contenido de la página a Storage
//     void* datos_pagina = pedir_pagina_storage(tabla->file, tabla->tag, nro_pagina);
//     // (pedir_pagina_storage debe enviar la solicitud y hacer sem_wait, 
//     // y la comu_storage debe recibir los datos y hacer sem_post)

//     // 2. Copiar los datos al frame
//     void* direccion_fisica_frame = memoria_interna + (nro_frame * TAM_BLOQUE);
//     memcpy(direccion_fisica_frame, datos_pagina, TAM_BLOQUE);
//     free(datos_pagina); // Liberar el buffer de comunicación

//     // 3. Crear y agregar la nueva entrada a la tabla de páginas
//     t_entrada_tabla_pag* nueva_entrada = malloc(sizeof(t_entrada_tabla_pag));
//     nueva_entrada->nro_pagina = nro_pagina;
//     nueva_entrada->nro_frame = nro_frame;
//     list_add(tabla->paginas, nueva_entrada);
//     tabla->ultima_pagina = (nro_pagina > tabla->ultima_pagina) ? nro_pagina : tabla->ultima_pagina;

//     // 4. Actualizar el frame
//     t_frame* frame = list_get(lista_frames, nro_frame);
//     frame->file = strdup(tabla->file);
//     frame->tag = strdup(tabla->tag);
//     frame->ultimo_acceso = time(NULL);
//     frame->bit_uso = 1;
//     frame->bit_modificado = 0;

//     log_info(LOGGER_WORKER, "Query <%d>: Memoria Add - File: <%s> - Tag: <%s> Pagina: <%d> Marco: <%d>", 
//              query_ejecutandose, tabla->file, tabla->tag, nro_pagina, nro_frame);
// }

// // NUEVA FUNCIÓN: Busca un frame libre o ejecuta el reemplazo.
// // Retorna el nro_frame listo para usar.
// int obtener_frame_disponible() {
//     if (frames_desponibles > 0) {
//         // Encontrar el primer frame libre
//         for (int i = 0; i < frames_totales; i++) {
//             t_frame* frame = list_get(lista_frames, i);
//             if (frame->file == NULL) {
//                 frames_desponibles--;
//                 return i; // Retorna el nro_frame libre
//             }
//         }
//     }

//     // No hay frames libres, ejecutar reemplazo
//     int victima_frame_idx = -1;
//     if (strcmp(ALGORITMO_REEMPLAZO, "LRU") == 0) {
//         victima_frame_idx = obtener_indice_lru();
//     } else if (strcmp(ALGORITMO_REEMPLAZO, "CLOCK-M") == 0) {
//         victima_frame_idx = obtener_indice_clock_m();
//     } else {
//         log_error(LOGGER_WORKER, "Algoritmo de reemplazo no soportado: %s", ALGORITMO_REEMPLAZO);
//         return -1; // Error
//     }

//     t_frame* frame_victima = list_get(lista_frames, victima_frame_idx);

//     // Encontrar la página de la víctima (CORRECCIÓN DEL ERROR LÓGICO)
//     int nro_pag_victima = -1;
//     t_tabla_pagina* tabla_victima = buscar_tabla_paginas(frame_victima->file, frame_victima->tag);
//     if(tabla_victima != NULL) {
//          for(int j=0; j < list_size(tabla_victima->paginas); j++) {
//             t_entrada_tabla_pag* entrada = list_get(tabla_victima->paginas, j);
//             if(entrada->nro_frame == victima_frame_idx) {
//                 nro_pag_victima = entrada->nro_pagina; 
//                 break;
//             }
//         }
//     }

//     if (nro_pag_victima == -1) {
//         log_error(LOGGER_WORKER, "Error crítico: Frame %d (víctima) no encontrado en ninguna tabla de páginas.", victima_frame_idx);
//         return -1;
//     }

//     // Si la víctima está modificada, flushear a Storage
//     if (frame_victima->bit_modificado == 1) {
//         log_info(LOGGER_WORKER, "Frame %d (página %s:%s/%d) está dirty. Flusheando...", 
//                  victima_frame_idx, frame_victima->file, frame_victima->tag, nro_pag_victima);
        
//         flush_frame(frame_victima, nro_pag_victima, victima_frame_idx);
//         // flush_frame DEBE ser sincrónico (enviar y sem_wait)
//     }

//     log_info(LOGGER_WORKER, GREEN "## Query <%d>: Se reemplaza la página <%s:%s>/<%d>...", 
//              query_ejecutandose, frame_victima->file, frame_victima->tag, nro_pag_victima);

//     // Liberar la entrada de la tabla de páginas antigua
//     liberar_en_tabla_pagina(frame_victima->file, frame_victima->tag, victima_frame_idx);
    
//     // Limpiar el frame
//     free(frame_victima->file); frame_victima->file = NULL;
//     free(frame_victima->tag); frame_victima->tag = NULL;
//     frame_victima->bit_modificado = 0;
//     frame_victima->bit_uso = 0;
//     frame_victima->ultimo_acceso = 0;

//     return victima_frame_idx; // Retorna el nro_frame de la víctima, ahora limpio
// }


// // NUEVA FUNCIÓN: Core de la paginación a demanda.
// // Retorna el nro_frame físico correspondiente a la página lógica.
// // Se encarga de traerla si no está (Page Fault).
// int traducir_direccion(char* file, char* tag, int nro_pagina) {
//     t_tabla_pagina* tabla = buscar_tabla_paginas(file, tag);

//     // 1. Si la tabla no existe, crearla vacía
//     if (tabla == NULL) {
//         tabla = malloc(sizeof(t_tabla_pagina));
//         tabla->file = strdup(file);
//         tabla->tag = strdup(tag);
//         tabla->paginas = list_create();
//         tabla->ultima_pagina = -1;
//         list_add(lista_tablas_paginas, tabla);
//     }

//     // 2. Buscar la entrada de página en la tabla
//     t_entrada_tabla_pag* entrada = NULL;
//     for (int i = 0; i < list_size(tabla->paginas); i++) {
//         t_entrada_tabla_pag* e = list_get(tabla->paginas, i);
//         if (e->nro_pagina == nro_pagina) {
//             entrada = e;
//             break;
//         }
//     }

//     // 3. Si la entrada no existe (Page Fault)
//     if (entrada == NULL) {
//         // 3a. Obtener un frame (libre o por reemplazo)
//         int nro_frame_nuevo = obtener_frame_disponible();
//         if (nro_frame_nuevo == -1) return -1; // Error

//         // 3b. Manejar el fault (pedir a storage, copiar a memoria, crear entrada)
//         manejar_page_fault(tabla, nro_pagina, nro_frame_nuevo);
        
//         return nro_frame_nuevo;
//     }

//     // 4. Si la entrada existe (Page Hit)
//     return entrada->nro_frame;
// }

// void read_mem(char* file, char* tag, int base, int size) {
//     char* buffer_resultado = malloc(size + 1);
//     memset(buffer_resultado, 0, size + 1);
//     int bytes_leidos = 0;

//     while (bytes_leidos < size) {
//         int direccion_logica_actual = base + bytes_leidos;
//         int nro_pagina_actual = floor((double)direccion_logica_actual / TAM_BLOQUE);
//         int offset_en_pagina = direccion_logica_actual % TAM_BLOQUE;

//         // 1. Traducir dirección (maneja Page Faults)
//         int nro_frame = traducir_direccion(file, tag, nro_pagina_actual);
//         if (nro_frame == -1) {
//             log_error(LOGGER_WORKER, "Error fatal al traducir dirección para READ. Abortando.");
//             free(buffer_resultado);
//             // (Aquí debería setearse fin_query = true y salir)
//             return; 
//         }

//         // 2. Simular Retardo de Acceso
//         usleep(RETARDO_MEMORIA * 1000);

//         // 3. Calcular bytes a leer en esta iteración
//         int bytes_disponibles_en_pagina = TAM_BLOQUE - offset_en_pagina;
//         int bytes_restantes_por_leer = size - bytes_leidos;
//         int bytes_a_leer_ahora = (bytes_disponibles_en_pagina < bytes_restantes_por_leer) 
//                                  ? bytes_disponibles_en_pagina 
//                                  : bytes_restantes_por_leer;

//         // 4. Ejecutar Lectura
//         void* direccion_fisica_origen = memoria_interna + (nro_frame * TAM_BLOQUE) + offset_en_pagina;
//         void* direccion_destino_buffer = buffer_resultado + bytes_leidos;
        
//         memcpy(direccion_destino_buffer, direccion_fisica_origen, bytes_a_leer_ahora);

//         // 5. Actualizar metadatos del frame (LRU / CLOCK)
//         t_frame* frame = list_get(lista_frames, nro_frame);
//         frame->bit_uso = 1;
//         frame->ultimo_acceso = time(NULL);

//         log_info(LOGGER_WORKER, "Query <%d>: Acción: <LEER> Dirección Física: %p (Frame %d, Offset %d) - %d bytes", 
//                  query_ejecutandose, direccion_fisica_origen, nro_frame, offset_en_pagina, bytes_a_leer_ahora);
        
//         bytes_leidos += bytes_a_leer_ahora;
//     }

//     // 6. Enviar resultado al Master (según consigna )
//     // enviar_lectura_master(query_ejecutandose, buffer_resultado, size);
//     log_info(LOGGER_WORKER, "READ completado. Contenido: %s", buffer_resultado);
//     free(buffer_resultado);
// }

// void write_mem(char* file, char* tag, int base, char* contenido) {
//     int size_contenido = strlen(contenido);
//     int bytes_escritos = 0;

//     while (bytes_escritos < size_contenido) {
//         int direccion_logica_actual = base + bytes_escritos;
//         int nro_pagina_actual = floor((double)direccion_logica_actual / TAM_BLOQUE);
//         int offset_en_pagina = direccion_logica_actual % TAM_BLOQUE;

//         // 1. Traducir dirección (maneja Page Faults)
//         int nro_frame = traducir_direccion(file, tag, nro_pagina_actual);
//         if (nro_frame == -1) {
//             log_error(LOGGER_WORKER, "Error fatal al traducir dirección para WRITE. Abortando.");
//             // (Aquí debería setearse fin_query = true y salir)
//             return;
//         }

//         // 2. Simular Retardo de Acceso
//         usleep(RETARDO_MEMORIA * 1000);

//         // 3. Calcular bytes a escribir en esta iteración
//         int bytes_disponibles_en_pagina = TAM_BLOQUE - offset_en_pagina;
//         int bytes_restantes_por_escribir = size_contenido - bytes_escritos;
//         int bytes_a_escribir_ahora = (bytes_disponibles_en_pagina < bytes_restantes_por_escribir)
//                                      ? bytes_disponibles_en_pagina
//                                      : bytes_restantes_por_escribir;

//         // 4. Ejecutar Escritura
//         void* direccion_fisica_destino = memoria_interna + (nro_frame * TAM_BLOQUE) + offset_en_pagina;
//         void* direccion_fuente_contenido = contenido + bytes_escritos;

//         memcpy(direccion_fisica_destino, direccion_fuente_contenido, bytes_a_escribir_ahora);

//         // 5. Actualizar metadatos del frame (LRU / CLOCK)
//         t_frame* frame = list_get(lista_frames, nro_frame);
//         frame->bit_uso = 1;
//         frame->bit_modificado = 1; // <- Marcado como "dirty"
//         frame->ultimo_acceso = time(NULL);

//         log_info(LOGGER_WORKER, "Query <%d>: Acción: <ESCRIBIR> Dirección Física: %p (Frame %d, Offset %d) - %d bytes", 
//                  query_ejecutandose, direccion_fisica_destino, nro_frame, offset_en_pagina, bytes_a_escribir_ahora);
        
//         bytes_escritos += bytes_a_escribir_ahora;
//     }
// }