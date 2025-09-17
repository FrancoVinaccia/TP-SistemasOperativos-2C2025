#include "include/gestor.h"

void ejecutar_ciclo_instruccion(t_query* query){
    while (1){
        t_instruccion* instruccion = query_interpreter(query);
        
        execute(query, instruccion);

        // TODO: manejo de devolucion a master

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

    char* line[100];
    int current_line = 0;
    while (fgets(line, sizeof(line), file) != NULL) {
        if (current_line == query->pc) {

            inst->nombre = calloc(1, 100);
            inst->file = calloc(1, 100);
            inst->tag = calloc(1, 100);
            inst->param1 = calloc(1, 100);
            inst->param2 = calloc(1, 100);
            
            sscanf(line, "%99s %99s:%99s %99s %99s", inst->nombre, inst->file, inst->tag, inst->param1, inst->param2);
            break; // Salir del bucle después de procesar la línea deseada
        }
        current_line++;
    }

    log_info(LOGGER_WORKER, GREEN "“## Query <%d>: FETCH - Program Counter: <%d> - <%s>", query->id, query->pc, inst->nombre);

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
    if (strcmp(nombre, "MATERIAS") == 0) return MATERIAS;
    if (strcmp(nombre, "DELETE") == 0) return DELETE;
    if (strcmp(nombre, "END") == 0) return END;
    return ERR;
}

void execute(t_query* query, t_instruccion* inst) {
    t_inst cod = string_to_inst(inst->nombre);
    switch(cod) {
        case CREATE:
            // Lógica para CREATE
            loguear_y_sumar_pc(query, inst);
            break;
        case TRUNCATE:
            // Lógica para TRUNCATE
            loguear_y_sumar_pc(query, inst);
            break;
        case READ:
            // Lógica para READ
            loguear_y_sumar_pc(query, inst);
            break;
        case WRITE:
            // Lógica para WRITE
            loguear_y_sumar_pc(query, inst);
            break;
        case FLUSH:
            // Lógica para FLUSH
            loguear_y_sumar_pc(query, inst);
            break;
        case COMMIT:
            // Lógica para COMMIT
            loguear_y_sumar_pc(query, inst);
            break;
        case TAG:
            // Lógica para TAG
            loguear_y_sumar_pc(query, inst);
            break;
        case DELETE:
            // Lógica para DELETE
            loguear_y_sumar_pc(query, inst);
            break;
        case END:
            // Lógica para END
            loguear_y_sumar_pc(query, inst);
            break;
        case ERR:
            log_error(LOGGER_WORKER, "Instrucción desconocida: %s", inst->nombre);
            break;
    }
}

void logear_y_sumar_pc(t_query* query, t_instruccion* inst) {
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