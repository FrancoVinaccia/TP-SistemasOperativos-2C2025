#include "include/gestor.h"

bool verificar_colas() {
    log_info(LOGGER_MASTER, "Hay %d procesos en cola_ready", list_size(cola_ready));
    return list_size(cola_exec) == 0 && list_size(cola_ready) == 0;
}

t_query* obtener_query_por_algoritmo() {
    if (strcmp(ALGORITMO_PLANIFICACION, "FIFO") == 0) {
        return obtener_proceso_fifo();
    } else if (strcmp(ALGORITMO_PLANIFICACION, "PRIORIDADES") == 0) {
        return obtener_proceso_prioridades();
    }
    return NULL;
}

t_query* obtener_proceso_fifo(){
    pthread_mutex_lock(&mutex_cola_ready);

    if(list_size(cola_ready) == 0) {
        pthread_mutex_unlock(&mutex_cola_ready);
        return NULL;
    }
    
    t_query* query_obtenida = list_remove(cola_ready, 0);

    pthread_mutex_unlock(&mutex_cola_ready);

    return query_obtenida;
}

t_query* obtener_proceso_prioridades(){
    //TODO:
    return NULL;
}

void ejecutar_query(t_worker* worker, t_query* query){
    query->estado = EXEC;

    pthread_mutex_lock(&mutex_cola_exec);
    list_add(cola_exec, query);
    pthread_mutex_unlock(&mutex_cola_exec);

    worker->qid_ejecutando = query->qid;
    worker->libre = false;

    enviar_query_worker(worker->socket, query);
}

void intentar_mover_a_execute(){
    for(int i = 0; i < list_size(lista_workers); i++){
        t_worker* worker = list_get(lista_workers, i);
        pthread_mutex_lock(&worker->mutex_worker);
        if (worker->libre){

            if(verificar_colas()) {
                log_warning(LOGGER_MASTER, "No hay procesos en READY ni en EXECUTE"); 
                log_warning(LOGGER_MASTER, "Se termina el programa");
                pthread_mutex_unlock(&worker->mutex_worker);

                terminar_master();
                return;
            }

        t_query* query = obtener_query_por_algoritmo();

        ejecutar_query(worker, query);

        pthread_mutex_unlock(&worker->mutex_worker); //raro
        }
    }
}

t_worker* buscar_worker_x_socket(int socket) {
    for(int i = 0; i < list_size(lista_workers); i++) {
        t_worker* worker = list_get(lista_workers, i);
        if(worker->socket == socket) {
            return worker;
        }
    }
    return NULL;
}

t_query* buscar_query_x_id(uint32_t id) {
    pthread_mutex_lock(&mutex_lista_queries);
    for(int i = 0; i < list_size(lista_queries); i++) {
        t_query* query = list_get(lista_queries, i);
        if(query->qid == id) {
            pthread_mutex_unlock(&mutex_lista_queries);
            return query;
        }
    }
    pthread_mutex_unlock(&mutex_lista_queries);
    return NULL;
}