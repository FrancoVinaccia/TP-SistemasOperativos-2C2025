#include "include/gestor.h"

bool fin_query = false;
int query_ejecutandose = -1;

void ejecutar_ciclo_instruccion(t_query* query){
    while (1){
        t_instruccion* instruccion = query_interpreter(query);
        
        execute(query, instruccion);
        
        if(check_interrupt(query->id, query->pc)) break;
    }
}

t_instruccion* query_interpreter(t_query* query) {
    t_instruccion* inst = malloc(sizeof(t_instruccion));
    char path[256];
    strcpy(path, PATH_SCRIPTS);
    strcat(path, query->path);

    FILE* file = fopen(path, "r");
    if (file == NULL) {
        log_error(LOGGER_WORKER, "Error al abrir la query: %s", path);
        return NULL;
    }

    char line[100];
    int current_line = 0;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (current_line == query->pc) {

            inst->nombre = calloc(1, 100);
            inst->file = calloc(1, 100);
            inst->tag = calloc(1, 100);
            inst->param1 = calloc(1, 100);
            inst->param2 = calloc(1, 100);
            
            // LÍNEA CORREGIDA PARA LEER File:Tag
            sscanf(line, "%99s %99[^:]%*c%99s %99s %99s", inst->nombre, inst->file, inst->tag, inst->param1, inst->param2);
            
            break; // Salir del bucle después de procesar la línea deseada
        }
        current_line++;
    }

    log_info(LOGGER_WORKER, GREEN "## Query <%d>: FETCH - Program Counter: <%d> - <%s>", query->id, query->pc, inst->nombre);
    fclose(file);

    return inst;
}

t_inst string_to_inst(char* nombre) {
    if (strcmp(nombre, "CREATE") == 0) return CREATE;
    if (strcmp(nombre, "TRUNCATE") == 0) return TRUNCATE;
    if (strcmp(nombre, "WRITE") == 0) return WRITE;
    if (strcmp(nombre, "FLUSH") == 0) return FLUSH;
    if (strcmp(nombre, "COMMIT") == 0) return COMMIT;
    if (strcmp(nombre, "READ") == 0) return READ;
    if (strcmp(nombre, "TAG") == 0) return TAG;
    if (strcmp(nombre, "DELETE") == 0) return DELETE;
    if (strcmp(nombre, "END") == 0) return END;
    return ERR;
}

bool check_interrupt(uint32_t id, int pc) {
    if(hay_interrupcion) {
        hay_interrupcion = false;
        enviar_query_interrupt(id, pc);
        log_info(LOGGER_WORKER, GREEN "## Query <%d>: Desalojada por pedido del Master", id);
        return true;
    } else if (fin_query) {
        fin_query = false;
        log_info(LOGGER_WORKER, GREEN "Se terminó la ejecución de la query <%d>", id);
        return true;
    }

    return false;
}

void execute(t_query* query, t_instruccion* inst) {
    t_inst cod = string_to_inst(inst->nombre);
    switch(cod) {
        case CREATE:
            enviar_file_tag_storage(inst->file, inst->tag, INST_CREATE);
            sem_wait(&sem_respuesta);

            manejar_fin_inst(query, inst);
            liberar_instruccion(inst);
            break;
        case TRUNCATE:
            enviar_truncate(inst->file, inst->tag, atoi(inst->param1));
            sem_wait(&sem_respuesta);

            manejar_fin_inst(query, inst);
            liberar_instruccion(inst);
            break;
        case WRITE:
            int rdo_write = write_mem(inst->file, inst->tag, atoi(inst->param1), inst->param2);
            if(rdo_write == 0) {
                fin_query = true;
                enviar_query(query->id, ERROR_QUERY);
            } else {
                loguear_y_sumar_pc(query, inst);
            }
            liberar_instruccion(inst);
            break;
        case READ:
            int rdo_read = read_mem(inst->file, inst->tag, atoi(inst->param1), atoi(inst->param2));
            if(rdo_read == 0) {
                fin_query = true;
                enviar_query(query->id, ERROR_QUERY);
            } else {
                loguear_y_sumar_pc(query, inst);
            }
            liberar_instruccion(inst);
            break;
        case TAG:
            enviar_tag(inst->file, inst->tag, inst->param1);
            sem_wait(&sem_respuesta);

            manejar_fin_inst(query, inst);
            liberar_instruccion(inst);
            break;
        case COMMIT:
            pthread_mutex_lock(&mutex_persistencia);
            int p_p = flush(inst->file, inst->tag);
            if(p_p != 0) {
                paginas_a_persistir = p_p;
                pthread_mutex_unlock(&mutex_persistencia);
                sem_wait(&sem_respuesta);

                pthread_mutex_lock(&mutex_rta);
                int rta = respuesta_memoria;
                respuesta_memoria = 0;
                pthread_mutex_unlock(&mutex_rta);

                if(rta == 1) {
                    log_info(LOGGER_WORKER, "Se realizo el flush correctamente antes del commit");
                } else {
                    log_error(LOGGER_WORKER, "Error al realizar el flush antes del commit para la query %d", query->id);
                    enviar_query(query->id, ERROR_QUERY);
                    fin_query = true;
                }
            } else {
                pthread_mutex_unlock(&mutex_persistencia);
            }

            enviar_file_tag_storage(inst->file, inst->tag, INST_COMMIT);
            sem_wait(&sem_respuesta);

            manejar_fin_inst(query, inst);
            liberar_instruccion(inst);
            break;
        case FLUSH:
            pthread_mutex_lock(&mutex_persistencia);
            int paginas_persistidas = flush(inst->file, inst->tag);
            if(paginas_persistidas != 0) {
                paginas_a_persistir = paginas_persistidas;
                pthread_mutex_unlock(&mutex_persistencia);
                sem_wait(&sem_respuesta);

                manejar_fin_inst(query, inst);
            } else {
                loguear_y_sumar_pc(query, inst);
                pthread_mutex_unlock(&mutex_persistencia);
            }
            liberar_instruccion(inst);
            break;
        case DELETE:
            enviar_file_tag_storage(inst->file, inst->tag, INST_DELETE);
            sem_wait(&sem_respuesta);

            manejar_fin_inst(query, inst);
            liberar_instruccion(inst);
            break;
        case END:
            enviar_query(query->id, FIN_QUERY);
            fin_query = true;
            loguear_y_sumar_pc(query, inst);
            liberar_instruccion(inst);
            break;
        case ERR:
            log_error(LOGGER_WORKER, "Instrucción desconocida: %s", inst->nombre);
            enviar_query(query->id, ERROR_QUERY);
            fin_query = true;
            liberar_instruccion(inst);
            break;
    }
}

void manejar_fin_inst(t_query* query, t_instruccion* inst) {
    pthread_mutex_lock(&mutex_rta);
    int rta = respuesta_memoria;
    respuesta_memoria = 0;
    pthread_mutex_unlock(&mutex_rta);

    if(rta == 1) {
        loguear_y_sumar_pc(query, inst);
    } else {
        log_error(LOGGER_WORKER, "Error al realizar el %s en storage para la query %d", inst->nombre, query->id);
        enviar_query(query->id, ERROR_QUERY);
        fin_query = true;
    }
}

void loguear_y_sumar_pc(t_query* query, t_instruccion* inst) {
    log_info(LOGGER_WORKER, GREEN "## Query <%d>: - Instrucción realizada: <%s>", query->id, inst->nombre);
    query->pc += 1;
}

void liberar_instruccion(t_instruccion* instruccion) {
    free(instruccion->nombre);
    free(instruccion->file);
    free(instruccion->tag);
    free(instruccion->param1);
    free(instruccion->param2);
    free(instruccion);
}