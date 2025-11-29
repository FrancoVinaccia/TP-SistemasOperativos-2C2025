#include "include/gestor.h"

int create_file_tag(char* file, char* tag) {
    char path_file[128];
    sprintf(path_file, "%s/files/%s", PUNTO_MONTAJE, file);

    char path_tag[256];
    sprintf(path_tag, "%s/%s", path_file, tag);
    
    mkdir(path_file, 0755);

    if(mkdir(path_tag, 0755) == -1) {
        log_error(LOGGER_STORAGE, "Tag %s existente para el file %s", tag, file);
        return 0;
    }

    char path_config[512];
    sprintf(path_config, "%s/metadata.config", path_tag);
    FILE* config = fopen(path_config, "w");
    if (config == NULL) {
        log_error(LOGGER_STORAGE, "Error al abrir el archivo config");
        return 0;
    }

    fprintf(config , "TAMAÑO=0\n");
    fprintf(config , "BLOCKS=[]\n");
    fprintf(config , "ESTADO=WORK_IN_PROGRESS\n");

    fclose(config);

    char path_logical[512];
    sprintf(path_logical, "%s/logical_blocks", path_tag);
    if(mkdir(path_logical, 0755) == -1) {
        log_error(LOGGER_STORAGE, "Error al crear la carpeta logical_blocks");
        return 0;
    }

    pthread_mutex_lock(&mutex_lista_files);
    
    t_file* f = NULL;
    for(int i=0; i < list_size(lista_files); i++) {
        t_file* aux = list_get(lista_files, i);
        if(strcmp(file, aux->file) == 0) {
            f = aux;
            break;
        }
    }

    if(f == NULL) {
        f = malloc(sizeof(t_file));
        f->file = strdup(file);
        f->tags = list_create();
        list_add(lista_files, f);
    }

    t_tag* t = malloc(sizeof(t_tag));
    t->tag = strdup(tag);
    t->path_tag = strdup(path_tag);
    t->path_logical = strdup(path_logical);
    t->config = iniciar_config(path_config, "METADATA");
    list_add(f->tags, t);

    pthread_mutex_unlock(&mutex_lista_files);

    return 1;
}

int truncate_op(char* file, char* tag, int tamanio_nuevo, uint32_t qid) {
    t_file* s_file = buscar_file(file);
    if(s_file == NULL) {
        log_error(LOGGER_STORAGE, "No se encontro el file %s", file);
        return 0;
    }
    t_tag* s_tag = buscar_tag(s_file->tags, tag);
    if(s_tag == NULL) {
        log_error(LOGGER_STORAGE, "No se encontro el tag %s", tag);
        return 0;
    }

    char* estado = config_get_string_value(s_tag->config, "ESTADO");
    if(strcmp(estado, "COMMITED") == 0) {
        log_error(LOGGER_STORAGE, "Escritura no permitida: El File:Tag %s:%s está en estado COMMITED", file, tag);
        return 0;
    }
    
    // calcular tamaño actual
    int tamanio_actual = config_get_int_value(s_tag->config, "TAMAÑO");

    int bloques_actuales = tamanio_actual / TAM_BLOQUES;
    int bloques_nuevos = tamanio_nuevo / TAM_BLOQUES;
    
    // calcular la diferencia y ver si se agrandará el tamaño o se achicará 
    if(tamanio_nuevo > tamanio_actual){
        int bloques_extra = bloques_nuevos - bloques_actuales;
        log_info(LOGGER_STORAGE, "Truncate: Agrandando %s:%s a %d bytes, se agregan %d bloques extras", file, tag, tamanio_nuevo, bloques_extra);
        return agrandar_file_tag(s_tag, bloques_actuales, bloques_extra, tamanio_nuevo, qid);
    } else if (tamanio_nuevo < tamanio_actual){
        log_info(LOGGER_STORAGE, "Truncate: Achicando %s:%s a %d bytes", file, tag, tamanio_nuevo);
        return achicar_file_tag(s_tag, bloques_nuevos, bloques_actuales, tamanio_nuevo, file, qid);
    } else {
        log_info(LOGGER_STORAGE, "Truncate: El tamaño de %s:%s ya es %d bytes", file, tag, tamanio_nuevo);
        return 1; 
    }


    return 1;
}

int agrandar_file_tag(t_tag* tag, int bloques_actuales, int bloques_extra, int tamanio_nuevo, uint32_t qid) {
    char path_block_0[512];
    sprintf(path_block_0, "%s/physical_blocks/block0000.dat", PUNTO_MONTAJE);

    int ultimo_bloque = bloques_actuales - 1;

    for(int i=1; i <= bloques_extra; i++) {
        char path[512];
        sprintf(path, "%s/%06d.dat", tag->path_logical, ultimo_bloque + i);

        // Crea el archivo y hace un hard_link de una
        if(link(path_block_0, path) == -1) {
            log_error(LOGGER_STORAGE, "Error al crear el link al bloque fisico 0 para %s", path);
            return 0;
        }

        log_info(LOGGER_STORAGE, GREEN "## <%d> - <%s> Se agregó el hard link del bloque lógico <%d> al bloque físico <0>", qid, tag->tag, ultimo_bloque + i);
    }

    char tam_nuevo_str[32];
    sprintf(tam_nuevo_str, "%d", tamanio_nuevo);
    config_set_value(tag->config, "TAMAÑO", tam_nuevo_str);

    agregar_bloques(tag->config, bloques_extra);

    config_save(tag->config);
    return 1;
}

void agregar_bloques(t_config* config, int bloques_extras) {
    // Obtenemos el array actual para trabajarlo como lista de strings.
    char** bloques_str_array = config_get_array_value(config, "BLOCKS");
    
    // Convertimos el array existente a una lista mutable.
    t_list* lista_bloques = NULL;
    if (bloques_str_array != NULL) {
        lista_bloques = string_to_array(bloques_str_array); // Asume que tienes una función para convertir array a list
        string_array_destroy(bloques_str_array);
    } else {
        lista_bloques = list_create();
    }

    // Agregamos los bloques extra ('0')
    for(int i = 0; i < bloques_extras; i++) {
        char* cero = string_itoa(0); // Crea un string "0"
        list_add(lista_bloques, cero);
    }
    
    // Reconstruimos el string final en formato [x,y,z]
    char* bloques_nuevos_str = string_new();
    string_append(&bloques_nuevos_str, "[");
    
    for (int i = 0; i < list_size(lista_bloques); i++) {
        char* nro_bloque = list_get(lista_bloques, i);
        string_append_with_format(&bloques_nuevos_str, "%s", nro_bloque);
        
        if (i < list_size(lista_bloques) - 1) {
            string_append(&bloques_nuevos_str, ",");
        }
    }
    string_append(&bloques_nuevos_str, "]");

    // Guardamos el string final
    config_set_value(config, "BLOCKS", bloques_nuevos_str);
    
    // Limpieza
    list_destroy_and_destroy_elements(lista_bloques, free);
    free(bloques_nuevos_str);
}

int achicar_file_tag(t_tag* tag, int bloques_nuevos, int bloques_actuales, int tamanio_nuevo, char* file_name, uint32_t qid) {
    char* bloques_str_con_corchetes = config_get_string_value(tag->config, "BLOCKS");
    char* bloques_str_sin_corchetes = string_substring(bloques_str_con_corchetes, 1, strlen(bloques_str_con_corchetes) - 2);

    // Convertimos en array de strings, ej: ["5", "2", "8"]
    char** bloques_str_array = string_split(bloques_str_sin_corchetes, ",");

    for (int i = bloques_actuales - 1; i >= bloques_nuevos; i--) {
        // a. Borrar el hard link
        char path_hard_link[512];
        sprintf(path_hard_link, "%s/%06d.dat", tag->path_logical, i);
        
        if (unlink(path_hard_link) == -1) {
            log_warning(LOGGER_STORAGE, "Error al borrar hard link: %s", path_hard_link);
            // No detenemos la ejecución, continuamos
        } else {
            log_info(LOGGER_STORAGE, GREEN "## <%d> - <%s>:<%s> Se eliminó el hard link del bloque lógico <%d> al bloque físico <%d>", 
                qid, file_name, tag->tag, i, atoi(bloques_str_array[i]));
        }

        int nro_bloque_fisico = atoi(bloques_str_array[i]);

        // Ignoramos el bloque 0, que nunca debe liberarse
        if (nro_bloque_fisico == 0) {
            continue;
        }

        char path_bloque_fisico[512];
        sprintf(path_bloque_fisico, "%s/physical_blocks/block%04d.dat", PUNTO_MONTAJE, nro_bloque_fisico);

        struct stat st;
        if (stat(path_bloque_fisico, &st) == -1) {
            log_error(LOGGER_STORAGE, "Error al hacer stat del bloque fisico: %s", path_bloque_fisico);
            continue; // Continuar al siguiente bloque
        }

        // st_nlink == 1 significa que el único "link" es el archivo mismo en physical_blocks
        // Por lo tanto, el hard link que borramos era el último que apuntaba a él.
        if (st.st_nlink == 1 && nro_bloque_fisico != 0) {
            log_info(LOGGER_STORAGE, GREEN "## <%d> - Bloque Físico Liberado - Número de Bloque: <%d>", qid, nro_bloque_fisico);
            marcar_bloque_en_bitmap(nro_bloque_fisico, 0); // 0 = LIBRE
        }
    }

    char tam_nuevo_str[32];
    sprintf(tam_nuevo_str, "%d", tamanio_nuevo);
    config_set_value(tag->config, "TAMAÑO", tam_nuevo_str);

    eliminar_bloques(tag->config, bloques_str_array, bloques_nuevos);

    config_save(tag->config);

    free(bloques_str_sin_corchetes);
    string_array_destroy(bloques_str_array);

    return 1;
}

void eliminar_bloques(t_config* config, char** bloques_str_array, int bloques_nuevos) {
    char* bloques_nuevos_str = string_new();
    string_append(&bloques_nuevos_str, "[");

    for (int i = 0; i < bloques_nuevos; i++) {
        string_append(&bloques_nuevos_str, bloques_str_array[i]);
        if (i < bloques_nuevos - 1) {
            string_append(&bloques_nuevos_str, ",");
        }
    }
    string_append(&bloques_nuevos_str, "]");
    config_set_value(config, "BLOCKS", bloques_nuevos_str);

    free(bloques_nuevos_str);
}


/*logica del flush_page
1 Debemos verificar que el File:Tag no esté COMMITED.   
2 Debemos verificar que la escritura no esté "fuera de límite" (nro_pag debe ser menor al total de bloques asignados).   
3.1 Si el bloque físico actual es el bloque 0 (porque el archivo recién se truncó),
 o si es un bloque compartido por otros hard links (es decir, st.st_nlink > 2), debemos realizar CoW.   
CoW significa: buscar un bloque físico nuevo y libre, escribir el contenido allí, y actualizar el hard link del bloque lógico para que apunte a este nuevo bloque físico.   

3.2 Si el bloque físico actual no es 0 y no es compartido (st.st_nlink == 2), podemos escribirlo directamente.

*/

int flush_page(char* file, char* tag, int nro_pag, char* contenido, int tam_contenido, uint32_t qid) {
    pthread_mutex_lock(&mutex_flush);
    // 1. Validaciones iniciales (File, Tag, Status)
    t_file* s_file = buscar_file(file);
    if(s_file == NULL) {
        log_error(LOGGER_STORAGE, "FLUSH: No se encontro el file %s", file);
        pthread_mutex_unlock(&mutex_flush);
        return 0;
    }
    t_tag* s_tag = buscar_tag(s_file->tags, tag);
    if(s_tag == NULL) {
        log_error(LOGGER_STORAGE, "FLUSH: No se encontro el tag %s", tag);
        pthread_mutex_unlock(&mutex_flush);
        return 0;
    }

    char* estado = config_get_string_value(s_tag->config, "ESTADO");
    if(strcmp(estado, "COMMITED") == 0) {
        log_error(LOGGER_STORAGE, "FLUSH: Escritura no permitida. %s:%s está COMMITED", file, tag);
        pthread_mutex_unlock(&mutex_flush);
        return 0;
    }

    // 2. Validación de límites
    int tamanio_actual = config_get_int_value(s_tag->config, "TAMAÑO");
    // Calculamos cuántos bloques tiene asignados el archivo actualmente
    int bloques_asignados = (tamanio_actual + TAM_BLOQUES - 1) / TAM_BLOQUES;
    
    // Nota: Si el tamaño es 0, bloques_asignados da 0, pero podría tener asignado el bloque 0.
    // Ajusta esta condición según si permites escribir en el bloque 0 cuando tamaño=0 (inicial).
    if (tamanio_actual > 0 && nro_pag >= bloques_asignados) {
        log_error(LOGGER_STORAGE, "FLUSH: Fuera de limite: %s:%s Pag %d. Max Bloques: %d", 
                 file, tag, nro_pag, bloques_asignados); 
        pthread_mutex_unlock(&mutex_flush);
        return 0;
    }

    // 3. Obtener Bloque Físico Actual
    char* bloques_str_con_corchetes = config_get_string_value(s_tag->config, "BLOCKS");
    char* bloques_str_sin_corchetes = string_substring(bloques_str_con_corchetes, 1, strlen(bloques_str_con_corchetes) - 2);
    char** bloques_str_array = string_split(bloques_str_sin_corchetes, ",");
    
    // Validación extra por si el array está vacío o nulo
    if (!bloques_str_array || !bloques_str_array[nro_pag]) {
        log_error(LOGGER_STORAGE, "FLUSH: Error al obtener ID de bloque físico para pag %d", nro_pag);
        if(bloques_str_array) string_array_destroy(bloques_str_array);
        free(bloques_str_sin_corchetes);
        pthread_mutex_unlock(&mutex_flush);
        return 0;
    }

    int nro_bloque_fisico_actual = atoi(bloques_str_array[nro_pag]);

    char path_bloque_fisico_actual[512];
    sprintf(path_bloque_fisico_actual, "%s/physical_blocks/block%04d.dat", PUNTO_MONTAJE, nro_bloque_fisico_actual);

    struct stat st;
    if (stat(path_bloque_fisico_actual, &st) == -1) {
        log_error(LOGGER_STORAGE, "FLUSH: Error stat bloque fisico %s", path_bloque_fisico_actual);
        string_array_destroy(bloques_str_array);
        free(bloques_str_sin_corchetes);
        pthread_mutex_unlock(&mutex_flush);
        return 0;
    }

    // 4. Preparar Buffer de Trabajo (Read-Modify-Write)
    char buffer_completo[TAM_BLOQUES];
    
    // Decisión de CoW (Copy on Write)
    bool es_bloque_cero = (nro_bloque_fisico_actual == 0);
    bool es_compartido = (st.st_nlink > 2); // >2 porque 1 es physical_blocks y 1 es mi logical actual

    if (es_bloque_cero || es_compartido) {
        // ==========================================================
        // CAMINO A: COPY-ON-WRITE (CoW)
        // ==========================================================

        // A.1 Buscar Bloque Nuevo
        int nro_bloque_fisico_nuevo = buscar_bloque_libre(); 
        if (nro_bloque_fisico_nuevo == -1) {
            log_error(LOGGER_STORAGE, "FLUSH: Espacio Insuficiente para CoW"); 
            string_array_destroy(bloques_str_array);
            free(bloques_str_sin_corchetes);
            pthread_mutex_unlock(&mutex_flush);
            return 0; 
        }

        log_info(LOGGER_STORAGE, "## <%d> - Bloque Físico Reservado - Número de Bloque: <%d>", qid, nro_bloque_fisico_nuevo);

        // A.2 LEER contenido viejo (Para preservar lo que no se sobrescribe)
        if (nro_bloque_fisico_actual == 0) {
            // Si era el bloque 0, asumimos que está lleno de '0' (o ceros binarios, según tu lógica de init)
            memset(buffer_completo, '0', TAM_BLOQUES); // O memset 0 si prefieres
        } else {
            FILE* f_viejo = fopen(path_bloque_fisico_actual, "rb");
            if (f_viejo) {
                fread(buffer_completo, 1, TAM_BLOQUES, f_viejo);
                fclose(f_viejo);
            } else {
                memset(buffer_completo, 0, TAM_BLOQUES); // Fallback
            }
        }

        // A.3 MODIFICAR el buffer con los datos nuevos
        // Copiamos SOLO los bytes recibidos sobre el buffer recuperado
        memcpy(buffer_completo, contenido, tam_contenido);

        // A.4 ESCRIBIR en el bloque NUEVO
        char path_bloque_fisico_nuevo[512];
        sprintf(path_bloque_fisico_nuevo, "%s/physical_blocks/block%04d.dat", PUNTO_MONTAJE, nro_bloque_fisico_nuevo);

        FILE* bloque_nuevo = fopen(path_bloque_fisico_nuevo, "wb");
        if (!bloque_nuevo) {
            log_error(LOGGER_STORAGE, "FLUSH: Error al abrir nuevo bloque %d", nro_bloque_fisico_nuevo);
            marcar_bloque_en_bitmap(nro_bloque_fisico_nuevo, 0); // Rollback bitmap
            string_array_destroy(bloques_str_array);
            free(bloques_str_sin_corchetes);
            pthread_mutex_unlock(&mutex_flush);
            return 0;
        }

        usleep(RETARDO_ACCESO_BLOQUE * 1000); // Simular retardo
        fwrite(buffer_completo, 1, TAM_BLOQUES, bloque_nuevo);
        fclose(bloque_nuevo);

        // A.5 Actualizar Hard Link (Puntero Lógico)
        char path_bloque_logico[512];
        sprintf(path_bloque_logico, "%s/%06d.dat", s_tag->path_logical, nro_pag);
        
        if (unlink(path_bloque_logico) != 0) {
            log_warning(LOGGER_STORAGE, "FLUSH: Error unlink link viejo %s", path_bloque_logico);
        } else {
            log_info(LOGGER_STORAGE, GREEN "## <%d> - <%s>:<%s>: Se eliminó el hard link del bloque lógico <%d> al bloque físico <%d>", 
                     qid, file, tag, nro_pag, nro_bloque_fisico_actual);
        }

        if (link(path_bloque_fisico_nuevo, path_bloque_logico) != 0) {
            log_error(LOGGER_STORAGE, "FLUSH: Error link nuevo %s -> %s", path_bloque_fisico_nuevo, path_bloque_logico);
        } else {
            log_info(LOGGER_STORAGE, GREEN "## <%d> - <%s>:<%s> Se agregó el hard link del bloque lógico <%d> al bloque físico <%d>", 
                     qid, file, tag, nro_pag, nro_bloque_fisico_nuevo);
        }

        // A.6 Actualizar Metadata (Array de bloques) en memoria y disco
        free(bloques_str_array[nro_pag]);
        char nuevo_nro_str[16];
        sprintf(nuevo_nro_str, "%d", nro_bloque_fisico_nuevo);
        bloques_str_array[nro_pag] = strdup(nuevo_nro_str);

        // Reconstrucción del string para config (reutilizando tu lógica)
        // Nota: Idealmente extraería esto a una función auxiliar "guardar_blocks_en_config"
        char* bloques_final_str = string_new();
        string_append(&bloques_final_str, "[");
        for (int i = 0; bloques_str_array[i] != NULL; i++) {
            string_append(&bloques_final_str, bloques_str_array[i]);
            if (bloques_str_array[i+1] != NULL) string_append(&bloques_final_str, ",");
        }
        string_append(&bloques_final_str, "]");
        
        config_set_value(s_tag->config, "BLOCKS", bloques_final_str);
        config_save(s_tag->config);
        free(bloques_final_str);

        // A.7 Verificar si el bloque ANTERIOR quedó huérfano (para liberarlo)
        if (!es_bloque_cero) {
            struct stat st_old;
            if (stat(path_bloque_fisico_actual, &st_old) == 0) {
                // Si nlink == 1, significa que solo queda el archivo en physical_blocks
                if (st_old.st_nlink == 1) {
                    log_info(LOGGER_STORAGE, GREEN "## <%d> - Bloque Físico Liberado - Número de Bloque: <%d>", qid, nro_bloque_fisico_actual);
                    marcar_bloque_en_bitmap(nro_bloque_fisico_actual, 0);
                }
            }
        }

    } else {
        // ==========================================================
        // CAMINO B: ESCRITURA DIRECTA (In-Place)
        // ==========================================================
        log_info(LOGGER_STORAGE, "FLUSH Directo: %s:%s Pag %d en Bloque %d.", file, tag, nro_pag, nro_bloque_fisico_actual);

        // B.1 LEER el bloque actual
        FILE* bloque_actual_lectura = fopen(path_bloque_fisico_actual, "rb");
        if (bloque_actual_lectura) {
            fread(buffer_completo, 1, TAM_BLOQUES, bloque_actual_lectura);
            fclose(bloque_actual_lectura);
        } else {
            // Raro que falle si stat dio ok, pero por seguridad:
            memset(buffer_completo, 0, TAM_BLOQUES);
        }

        // B.2 MODIFICAR (Solo pisamos la parte nueva)
        memcpy(buffer_completo, contenido, tam_contenido);

        // B.3 ESCRIBIR (Sobrescribimos el mismo archivo físico)
        FILE* bloque_actual_escritura = fopen(path_bloque_fisico_actual, "wb");
        if (!bloque_actual_escritura) {
            log_error(LOGGER_STORAGE, "FLUSH: Error al abrir bloque %d para escritura", nro_bloque_fisico_actual);
            string_array_destroy(bloques_str_array);
            free(bloques_str_sin_corchetes);
            pthread_mutex_unlock(&mutex_flush);
            return 0;
        }

        usleep(RETARDO_ACCESO_BLOQUE * 1000); // Simular retardo
        fwrite(buffer_completo, 1, TAM_BLOQUES, bloque_actual_escritura);
        fclose(bloque_actual_escritura);
    }

    // Limpieza final
    string_array_destroy(bloques_str_array);
    free(bloques_str_sin_corchetes);

    log_info(LOGGER_STORAGE, GREEN "## <%d> - Bloque Lógico Escrito <%s>:<%s> - Número de Bloque: <%d>", qid, file, tag, nro_pag);

    pthread_mutex_unlock(&mutex_flush);
    return 1;
}

int tag(char* file, char* tag, char* tag_destino) {
    t_file* s_file = buscar_file(file);
    if(s_file == NULL) {
        log_error(LOGGER_STORAGE, "No se encontro la el file %s", file);
        return 0;
    }
    t_tag* s_tag = buscar_tag(s_file->tags, tag);
    if(s_tag == NULL) {
        log_error(LOGGER_STORAGE, "No se encontro la el tag %s", tag);
        return 0;
    }

    if (buscar_tag(s_file->tags, tag_destino) != NULL) {
        log_error(LOGGER_STORAGE, "TAG: El tag destino %s:%s ya existe", file, tag_destino);
        return 0;
    }

    char path_tag_destino[256];
    // Usar snprintf
    snprintf(path_tag_destino, sizeof(path_tag_destino), "%s/files/%s/%s", PUNTO_MONTAJE, file, tag_destino); 
    if (mkdir(path_tag_destino, 0755) == -1) {
        log_error(LOGGER_STORAGE, "TAG: Error al crear directorio %s", path_tag_destino);
        return 0;
    }

    char path_logical_destino[512];
    // CORREGIDO: Usar snprintf
    snprintf(path_logical_destino, sizeof(path_logical_destino), "%s/logical_blocks", path_tag_destino);
    if (mkdir(path_logical_destino, 0755) == -1) {
        log_error(LOGGER_STORAGE, "TAG: Error al crear directorio %s", path_logical_destino);
        return 0;
    }

    char path_meta_origen[500];
    // CORREGIDO: Usar snprintf
    snprintf(path_meta_origen, sizeof(path_meta_origen), "%s/metadata.config", s_tag->path_tag);
    
    char path_meta_destino[500];
    // CORREGIDO: Usar snprintf (Línea 443 original)
    snprintf(path_meta_destino, sizeof(path_meta_destino), "%s/metadata.config", path_tag_destino);

    char command[1024];
    // CORREGIDO: Usar snprintf (Línea 446 original)
    snprintf(command, sizeof(command), "cp %s %s", path_meta_origen, path_meta_destino);
    system(command);

    char* bloques_str_con_corchetes = config_get_string_value(s_tag->config, "BLOCKS"); // "[2,3,4]"
    char* bloques_str_sin_corchetes = string_substring(bloques_str_con_corchetes, 1, strlen(bloques_str_con_corchetes) - 2); // "2,3,4"
    char** bloques_str_array = string_split(bloques_str_sin_corchetes, ","); // ["2", "3", "4"]

    int i = 0;
    while(bloques_str_array[i] != NULL) {
        int nro_bloque_fisico = atoi(bloques_str_array[i]);
        
        char path_bloque_fisico[512];
        // Usar snprintf
        snprintf(path_bloque_fisico, sizeof(path_bloque_fisico), "%s/physical_blocks/block%04d.dat", PUNTO_MONTAJE, nro_bloque_fisico);
        
        char path_nuevo_link[600];
        // CORREGIDO: Usar snprintf (Línea 461 original)
        snprintf(path_nuevo_link, sizeof(path_nuevo_link), "%s/%06d.dat", path_logical_destino, i);

        if (link(path_bloque_fisico, path_nuevo_link) == -1) {
            log_error(LOGGER_STORAGE, "TAG: Error al recrear hard link para bloque %d", i);
        }
        i++;
    }

    t_config* config_destino = iniciar_config(path_meta_destino, "METADATA");
    config_set_value(config_destino, "ESTADO", "WORK_IN_PROGRESS");
    config_save(config_destino);

    t_tag* t_destino = malloc(sizeof(t_tag));
    t_destino->tag = strdup(tag_destino);
    t_destino->path_tag = strdup(path_tag_destino);
    t_destino->path_logical = strdup(path_logical_destino);
    t_destino->config = config_destino;
    
    list_add(s_file->tags, t_destino);

    log_info(LOGGER_STORAGE, "TAG: Se creó %s:%s a partir de %s:%s", file, tag_destino, file, tag);

    free(bloques_str_sin_corchetes);
    string_array_destroy(bloques_str_array);

    return 1;
}

//LOGICA DE COMMIT
    // Te fijas si no esta commited, si lo esta return 1

    // Obtenes la lista de bloques logicos y a que fisico apuntan

    // Por cada bloque logico haces lo siguiente:
    //  - Lee el contenido del bloque fisico
    //  - Calcula el hash de dicho contenido
    //  - Busca en el config de hash si existe algun bloque con ese hash
    //      - Si existe:
    //        - Obtiene el numero de bloque fisico asociado a ese hash
    //        - Cambia el hard link del bloque logico para que apunte a ese bloque fisico
    //        - Marca como libre el bloque fisico que estaba apuntando antes 
    //      - Si no existe:
    //        - Crea una nueva entrada en el config de hash con el hash del contenido y el numero de bloque fisico actual
    //        - No haces nada con el bloque fisico actual

int commit(char* file, char* tag, uint32_t qid) {
    t_file* s_file = buscar_file(file);
    if (s_file == NULL) {
        log_error(LOGGER_STORAGE, "COMMIT: No se encontró el file %s", file);
        return 0; // Error: File inexistente
    }

    t_tag* s_tag = buscar_tag(s_file->tags, tag);
    if (s_tag == NULL) {
        log_error(LOGGER_STORAGE, "COMMIT: No se encontró el tag %s:%s", file, tag);
        return 0; // Error: Tag inexistente
    }

    // Te fijas si no esta commited, si lo esta return 1
    char* estado = config_get_string_value(s_tag->config, "ESTADO");
    if (strcmp(estado, "COMMITED") == 0) {
        log_info(LOGGER_STORAGE, "COMMIT: El File:Tag %s:%s ya estaba en estado COMMITED", file, tag);
        return 1; // No es un error, solo no hacemos nada
    }

    // Cargamos el índice de Hashes
    char path_hash_index[256];
    sprintf(path_hash_index, "%s/block_hash_index.config", PUNTO_MONTAJE);
    t_config* hash_index_config = config_create(path_hash_index);
    if(hash_index_config == NULL) {
        log_error(LOGGER_STORAGE, "COMMIT: Error fatal al abrir block_hash_index.config");
        return 0;
    }

    // Obtenes la lista de bloques logicos y a que fisico apuntan
    char* bloques_str_con_corchetes = config_get_string_value(s_tag->config, "BLOCKS");
    char* bloques_str_sin_corchetes = string_substring(bloques_str_con_corchetes, 1, strlen(bloques_str_con_corchetes) - 2);
    char** bloques_str_array = string_split(bloques_str_sin_corchetes, ",");

    int i = 0;
    bool se_hizo_commit = false; // Para saber si guardamos el hash_index

    // Por cada bloque logico haces lo siguiente:
    while(bloques_str_array[i] != NULL) {
        int nro_bloque_fisico_actual = atoi(bloques_str_array[i]);
        
        // El bloque 0 (vacío) nunca se deduplica y se ignora
        if (nro_bloque_fisico_actual == 0) {
            i++;
            continue;
        }

        // - Lee el contenido del bloque fisico
        char* contenido = leer_bloque_fisico(nro_bloque_fisico_actual);
        if (contenido == NULL) {
            log_error(LOGGER_STORAGE, "COMMIT: Error al leer contenido de bloque físico %d. Abortando commit.", nro_bloque_fisico_actual);
            config_destroy(hash_index_config);
            free(bloques_str_sin_corchetes);
            string_array_destroy(bloques_str_array);
            return 0;
        }

        // - Calcula el hash de dicho contenido
        char* hash = crypto_md5(contenido, TAM_BLOQUES);
        
        // - Busca en el config de hash si existe algun bloque con ese hash
        if (config_has_property(hash_index_config, hash)) {
            //      - Si existe: (DEDUPLICAR)
            char* bloque_existente_str = config_get_string_value(hash_index_config, hash);
            int nro_bloque_fisico_existente = atoi(bloque_existente_str + 5); // Saltea "block"

            if (nro_bloque_fisico_actual != nro_bloque_fisico_existente) {
                // El bloque actual apunta a un bloque que no es el "oficial" con ese hash
                log_info(LOGGER_STORAGE, GREEN "## <%d> - <%s>:<%s> Bloque Lógico <%d> se reasigna de <%d> a <%d>", 
                    qid, file, tag, i, nro_bloque_fisico_actual, nro_bloque_fisico_existente);

                // - Cambia el hard link del bloque logico para que apunte a ese bloque fisico
                char path_bloque_logico[512];
                sprintf(path_bloque_logico, "%s/%06d.dat", s_tag->path_logical, i);
                
                char path_bloque_fisico_existente[512];
                sprintf(path_bloque_fisico_existente, "%s/physical_blocks/block%04d.dat", PUNTO_MONTAJE, nro_bloque_fisico_existente);

                unlink(path_bloque_logico); // Borra link viejo
                log_info(LOGGER_STORAGE, GREEN "## <%d> - <%s>:<%s> Se eliminó el hard link del bloque lógico <%d> al bloque físico <%d>",
                    qid, file, tag, i, nro_bloque_fisico_actual);

                if (link(path_bloque_fisico_existente, path_bloque_logico) == -1) { // Crea link nuevo
                    log_error(LOGGER_STORAGE, "COMMIT: Error CRITICO al re-linkear bloque %d a %d", i, nro_bloque_fisico_existente);
                }
                log_info(LOGGER_STORAGE, GREEN "## <%d> - <%s>:<%s> Se agregó el hard link del bloque lógico <%d> al bloque físico <%d>",
                    qid, file, tag, i, nro_bloque_fisico_existente);


                // - Actualiza el array en memoria para guardarlo en metadata
                free(bloques_str_array[i]);
                char nro_str[10];
                sprintf(nro_str, "%d", nro_bloque_fisico_existente);
                bloques_str_array[i] = strdup(nro_str);

                // - Marca como libre el bloque fisico que estaba apuntando antes (si quedó huérfano)
                char path_bloque_fisico_actual[512];
                sprintf(path_bloque_fisico_actual, "%s/physical_blocks/block%04d.dat", PUNTO_MONTAJE, nro_bloque_fisico_actual);
                
                struct stat st;
                if (stat(path_bloque_fisico_actual, &st) == -1) {
                    log_warning(LOGGER_STORAGE, "COMMIT: Error al hacer stat del bloque fisico %d", nro_bloque_fisico_actual);
                } else if (st.st_nlink == 1) { // 1 = solo el archivo en physical_blocks
                    log_info(LOGGER_STORAGE, "Bloque Físico Liberado: %s:%s Número de Bloque: %d (por deduplicación)", file, tag, nro_bloque_fisico_actual);
                    marcar_bloque_en_bitmap(nro_bloque_fisico_actual, 0); // 0 = LIBRE
                }
            }
            
        } else {
            //      - Si no existe: (BLOQUE NUEVO)
            log_info(LOGGER_STORAGE, "COMMIT: Bloque %d (%s:%s) es nuevo. Agregando al hash index (Hash: %s).", nro_bloque_fisico_actual, file, tag, hash);
            actualizar_block_hash_index(hash_index_config, contenido, nro_bloque_fisico_actual);
            se_hizo_commit = true; // Marcamos que hay que guardar el hash_index
        }
        
        free(contenido);
        free(hash);
        i++;
    }

    // Guardamos el block_hash_index.config SI le agregamos algo
    if(se_hizo_commit) {
        config_save(hash_index_config);
    }
    config_destroy(hash_index_config);


    // Actualizar metadata.config del tag
    // (Re-usamos la lógica de eliminar_bloques para reconstruir el string del array)
    eliminar_bloques(s_tag->config, bloques_str_array, i); 
    
    config_set_value(s_tag->config, "ESTADO", "COMMITED");
    config_save(s_tag->config);

    log_info(LOGGER_STORAGE, "Commit de File:Tag %s:%s realizado con éxito", file, tag);

    // Limpieza
    free(bloques_str_sin_corchetes);
    string_array_destroy(bloques_str_array);

    return 1;
}

int delete(char* file, char* tag, uint32_t qid) {
    pthread_mutex_lock(&mutex_delete);
    t_file* s_file = buscar_file(file);
    if (s_file == NULL) {
        log_error(LOGGER_STORAGE, "DELETE: No se encontró el file %s", file);
        pthread_mutex_unlock(&mutex_delete);
        return 0;
    }

    t_tag* s_tag = buscar_tag(s_file->tags, tag);
    if (s_tag == NULL) {
        log_error(LOGGER_STORAGE, "DELETE: No se encontró el tag %s:%s", file, tag);
        pthread_mutex_unlock(&mutex_delete);
        return 0;
    }

    if(strcmp(file, "initial_file") == 0 && strcmp(tag, "BASE") == 0) {
        log_error(LOGGER_STORAGE, "DELETE: No se puede eliminar initial_file:BASE");
        pthread_mutex_unlock(&mutex_delete);
        return 0;
    }
    
    int tamanio = config_get_int_value(s_tag->config, "TAMAÑO");
    int bloques = tamanio / TAM_BLOQUES;
    achicar_file_tag(s_tag, 0, bloques, 0, file, qid);

    char path_meta[512];
    sprintf(path_meta, "%s/metadata.config", s_tag->path_tag);
    
    if (remove(path_meta) == -1) { // Borra metadata.config
        log_warning(LOGGER_STORAGE, "DELETE: No se pudo borrar %s", path_meta);
    }
    
    if (rmdir(s_tag->path_logical) == -1) { // Borra logical_blocks/
        log_warning(LOGGER_STORAGE, "DELETE: No se pudo borrar %s", s_tag->path_logical);
    }

    if (rmdir(s_tag->path_tag) == -1) { // Borra .../FILE/TAG/
        log_warning(LOGGER_STORAGE, "DELETE: No se pudo borrar %s", s_tag->path_tag);
    }

    liberar_tag(s_file, s_tag);
    pthread_mutex_unlock(&mutex_delete);
    return 1;
} 

t_file* buscar_file(char* file) {
    t_file* resultado = NULL;
    
    pthread_mutex_lock(&mutex_lista_files); 
    for(int i=0; i < list_size(lista_files); i++) {
        t_file* ft = list_get(lista_files, i);
        if(strcmp(file, ft->file) == 0) {
            resultado = ft;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_files); 
    
    return resultado;
}

t_tag* buscar_tag(t_list* tags, char* tag) {
    for(int i=0; i < list_size(tags); i++) {
        t_tag* ft = list_get(tags, i);
        if(strcmp(tag, ft->tag) == 0) {
            return ft;
        }
    }
    return NULL;
}

void liberar_tag(t_file* file, t_tag* tag) {
    for(int i=0; i < list_size(file->tags); i++) {
        t_tag* ft = list_get(file->tags, i);
        if(strcmp(tag->tag, ft->tag) == 0) {
            list_remove(file->tags, i);
            break;
        }
    }

    free(tag->tag);
    free(tag->path_tag);
    free(tag->path_logical);
    config_destroy(tag->config);
    free(tag);
}


/*
rojo escribio hola en el bloque 4
azul escribio hola en el bloque 9

azul escribio mundo en el bloque 5

rojo commit
busca en el hash config el hash de hola
no lo encontro, crea el hash, lo guarda y no hace nada con el bloque

azul commit
buscar en el hash config el hash de hola
encontro que en el bloque 4 esta hola
azul cambia hacia donde apunta su bloque logico 0 (antes apuntaba al 9) para que apunte al 4 Y marca como libre el bloque 9

busca en el hsah config el hash mundo
no lo encontro, crea el hash, lo guarda y no hace nada con el bloque

metadata de rojo
BLOCK=[4]

metadata de azul
BLOCK=[4,5]
*/