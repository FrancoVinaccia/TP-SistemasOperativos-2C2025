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
t_query* query_menor_prioridad(){ //Obtiene la query con prioridad NUMERICA mas chica, o sea la de mas alta prioridad
    t_query* query_prioritaria = list_get(cola_ready,0);

    //encontramos query de menor prioridad
    for (int i = 1; i < list_size(cola_ready); i++){
        t_query* query_temp = list_get(cola_ready,i);

        if(query_prioritaria->prioridad > query_temp->prioridad){
            query_prioritaria = query_temp;
        }
    }
    // la sacamos de la lista
    for(int i = 0; i< list_size(cola_ready); i++){
        t_query* query_temp = list_get(cola_ready,i);
        if(query_prioritaria->qid == query_temp->qid){
            list_remove(cola_ready, i);
            break;
        }
    }

    return query_prioritaria;
}

t_query* query_menor_prioridad_exec(){ //Obtiene la query con prioridad NUMERICA mas grande, o sea la de mas baja prioridad
    t_query* query_prioritaria = list_get(cola_exec,0);

    //encontramos query de menor prioridad
    for (int i = 1; i < list_size(cola_exec); i++){
        t_query* query_temp = list_get(cola_exec,i);

        if(query_prioritaria->prioridad < query_temp->prioridad){
            query_prioritaria = query_temp;
        }
    }

    return query_prioritaria;
}

t_query* obtener_proceso_prioridades(){
    pthread_mutex_lock(&mutex_cola_ready);

    if(list_size(cola_ready) == 0) {
        pthread_mutex_unlock(&mutex_cola_ready);
        return NULL;
    }

    t_query* query_obtenida = query_menor_prioridad();

    pthread_mutex_unlock(&mutex_cola_ready);

    return query_obtenida;
}

void ejecutar_query(t_worker* worker, t_query* query){
    query->estado = EXEC;
    query->cant_ejecuciones_actual += 1;

    pthread_mutex_lock(&mutex_cola_exec);
    list_add(cola_exec, query);
    pthread_mutex_unlock(&mutex_cola_exec);

    worker->qid_ejecutando = query->qid;
    worker->libre = false;

    enviar_query_worker(worker->socket, query);
}

void intentar_mover_a_execute(){
    bool encontro_worker_libre = false;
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

            encontro_worker_libre = true;
        }
    }
    if(encontro_worker_libre){
        return;
    } 
    if(strcmp(ALGORITMO_PLANIFICACION, "PRIORIDADES") == 0){
        
        t_query* query_exec_menor_prioridad = query_menor_prioridad_exec(); //esta es la query de menor prioridad ejecutando

        t_query* query_ready_mayor_prioridad = obtener_query_por_algoritmo(); // esta es la query esperando a ejecutar de mayor prioridad

        if(query_ready_mayor_prioridad->prioridad < query_exec_menor_prioridad->prioridad){ // entra aca si hay que desalojar
            // hay que encontrar el worker que esta ejecutando la query de menor prioridad
            t_worker* worker_menor_prioridad = NULL;
            
            for(int i = 0; i < list_size(lista_workers); i++){
            
                t_worker* worker_temp = list_get(lista_workers,i);
                if(worker_temp->qid_ejecutando == query_exec_menor_prioridad->qid){
                    worker_menor_prioridad = worker_temp;
                    break;        
                }                
            }
            //Aca deberiamos mandarle al worker que deje de ejecutar y despues le mandamos la nueva query
            // esto iba en comunicaciones :P
            t_paquete* paquete_desalojo = crear_paquete_con_codigo_de_operacion(INTERRUPCION);
            if (enviar_paquete(paquete_desalojo, worker_menor_prioridad->socket) == -1) {
                log_error(LOGGER_MASTER, "Error al enviar INTERRUPCION al WORKER");
            }
            eliminar_paquete(paquete_desalojo);

            query_exec_menor_prioridad->estado = READY; // cambiamos a ready la vieja
            pthread_mutex_lock(&mutex_cola_exec); 
            for(int i = 0; i < list_size(cola_exec); i++){ // la sacamos de la cola exec
                t_query* temp = list_get(cola_exec,i);
                if (query_exec_menor_prioridad->qid == temp->qid){
                    list_remove(cola_exec,i);
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_cola_exec);

            pthread_mutex_lock(&mutex_cola_ready);
            list_add(cola_ready, query_exec_menor_prioridad); // la agregamos a ready
            pthread_mutex_unlock(&mutex_cola_ready);

            empezar_temporizador_prioridad(query_exec_menor_prioridad->qid);

            ejecutar_query(worker_menor_prioridad, query_ready_mayor_prioridad);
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

void empezar_temporizador_prioridad (uint32_t qid){
    pthread_t hilo_temporizador;

    t_temporizador* temp = malloc(sizeof(t_temporizador));
    temp->qid = qid;

    if(pthread_create(&hilo_temporizador, NULL, ejecutar_temporizador,(void*)temp) != 0) {
        log_error(LOGGER_MASTER, "Error al hacer el hilo temporizador");
        return;
    }

    pthread_detach(hilo_temporizador);
}

void* ejecutar_temporizador(void* args) {
    t_temporizador* temp = (t_temporizador*) args;

    // Obtener la query (Esta parte asume que la Query ya fue añadida a lista_queries)
    t_query* query = buscar_query_x_id(temp->qid); 

    if (query == NULL) { // Si la Query fue eliminada (por desconexión de QC), salimos
        free(temp);
        return NULL;
    }

    int cant_ejecuciones_al_entrar = query->cant_ejecuciones_actual;

    // La Query debe estar en READY y no haber sido ejecutada (o desalojada y vuelta a READY)
    while(cant_ejecuciones_al_entrar == query->cant_ejecuciones_actual && query->estado == READY) {
        usleep(TIEMPO_AGING * 1000);

        // Volvemos a chequear después del sleep
        if(cant_ejecuciones_al_entrar == query->cant_ejecuciones_actual && query->estado == READY) {
            
            pthread_mutex_lock(&query->mutex_query); // Proteger la prioridad
            int prioridad_anterior = query->prioridad;
            
            if (query->prioridad > 0) { // Solo reducimos si la prioridad no es ya 0 (la más alta)
                query->prioridad -= 1; 

                // LOG OBLIGATORIO DE CAMBIO DE PRIORIDAD
                log_info(LOGGER_MASTER, "##<%d> Cambio de prioridad: <%d> -> <%d>", 
                         query->qid, prioridad_anterior, query->prioridad);
            }
            
            pthread_mutex_unlock(&query->mutex_query);

            // Intentar desalojo
            intentar_mover_a_execute();
        }
    }

    free(temp);
    return NULL;
}