#include "include/gestor.h"

uint32_t contador_qids = 0;

t_log* LOGGER_MASTER;
t_config* CONFIG_MASTER;

char* PUERTO_ESCUCHA_QUERY;
char* PUERTO_ESCUCHA_WORKER;
char* ALGORITMO_PLANIFICACION;
int TIEMPO_AGING;
char* LOG_LEVEL;
char* IP_MASTER;

int socket_server_query;
int socket_server_worker;

pthread_t hilo_server_query;
pthread_t hilo_server_worker;

pthread_mutex_t mutex_qid;

pthread_mutex_t mutex_cola_ready;
pthread_mutex_t mutex_cola_exec;

bool master_terminado = false;
bool inicio_master = true;

t_list* cola_ready;
t_list* cola_exec;

t_list* lista_queries;
t_list* lista_workers;

pthread_mutex_t mutex_lista_queries;
pthread_mutex_t mutex_lista_workers;
pthread_mutex_t mutex_interrupcion;

sem_t sem_interrupcion;
sem_t sem_inicio;

int main(int argc, char* argv[]) {

    if(argc != 2) {
        printf("Uso: %s [config]", argv[0]);
        return -1;
    }

    signal(SIGPIPE, SIG_IGN);

    char* config = argv[1];

    inicializar_config(config);
    iniciar_conexiones();
    iniciar_master();

    getchar(); // Espera a que el usuario presione Enter para iniciar
    if(strcmp(ALGORITMO_PLANIFICACION, "PRIORIDADES") == 0) {
        for(int i=0; i < list_size(lista_queries); i++) {
            sem_post(&sem_inicio);
        }
    }
    inicio_master = false;
    intentar_mover_a_execute();

    pthread_exit(NULL);
    return 0;
}

void inicializar_config(char* arg) {
    char config_path[256];
    strcpy(config_path, "../configs/");
    strcat(config_path, arg);
    strcat(config_path, ".config");

    LOGGER_MASTER = iniciar_logger("master.log", "MASTER");
    CONFIG_MASTER = iniciar_config(config_path, "MASTER");

    t_config* CONFIG_PATH = iniciar_config(IPS_PATH, "IPS");

    PUERTO_ESCUCHA_WORKER = config_get_string_value(CONFIG_MASTER, "PUERTO_ESCUCHA_WORKER");
    PUERTO_ESCUCHA_QUERY = config_get_string_value(CONFIG_MASTER, "PUERTO_ESCUCHA_QUERY");
    ALGORITMO_PLANIFICACION= config_get_string_value(CONFIG_MASTER, "ALGORITMO_PLANIFICACION");
    TIEMPO_AGING = config_get_int_value(CONFIG_MASTER, "TIEMPO_AGING");
    LOG_LEVEL = config_get_string_value(CONFIG_MASTER, "LOG_LEVEL");
    
    IP_MASTER = config_get_string_value(CONFIG_PATH, "IP_MASTER");
}

void iniciar_master() {
    cola_ready = list_create();
    cola_exec = list_create();

    lista_queries = list_create();
    lista_workers = list_create();

    pthread_mutex_init(&mutex_cola_ready, NULL);
    pthread_mutex_init(&mutex_cola_exec, NULL);
    pthread_mutex_init(&mutex_qid, NULL);

    pthread_mutex_init(&mutex_lista_queries, NULL);
    pthread_mutex_init(&mutex_lista_workers, NULL);
    pthread_mutex_init(&mutex_interrupcion, NULL);

    sem_init(&sem_interrupcion, 0, 0);
    sem_init(&sem_inicio, 0, 0);
}

void iniciar_conexiones() {
    // Servidor Query
    socket_server_query = iniciar_servidor(PUERTO_ESCUCHA_QUERY, LOGGER_MASTER, IP_MASTER, "MASTER_QUERY");
    if (socket_server_query == -1) {
        log_error(LOGGER_MASTER, "No se pudo iniciar el servidor de Master-Query.");
        return;
    }
    log_info(LOGGER_MASTER, "Servidor Master-Query iniciado y escuchando en el puerto %s \n", PUERTO_ESCUCHA_QUERY);

    // Servidor Worker
    socket_server_worker = iniciar_servidor(PUERTO_ESCUCHA_WORKER, LOGGER_MASTER, IP_MASTER, "MASTER_WORKER");
    if (socket_server_worker == -1) {
        log_error(LOGGER_MASTER, "No se pudo iniciar el servidor de Master-Worker.");
        return;
    }
    log_info(LOGGER_MASTER, "Servidor Master-Worker iniciado y escuchando en el puerto %s \n", PUERTO_ESCUCHA_WORKER);

    // Iniciar hilos
    pthread_create(&hilo_server_query, NULL, escuchar_query, NULL);
    pthread_detach(hilo_server_query);

    pthread_create(&hilo_server_worker, NULL, escuchar_worker, NULL);
    pthread_detach(hilo_server_worker);
}

void* escuchar_query() {
    log_info(LOGGER_MASTER, "El hilo de escuchar_query ha iniciado");
    server_escuchar("MASTER-QUERY", socket_server_query);
    if(!master_terminado) log_warning(LOGGER_MASTER, "El servidor de master_query termino inesperadamente.");
    return NULL;
}

void* escuchar_worker() {
    log_info(LOGGER_MASTER, "El hilo de escuchar_worker ha iniciado");
    server_escuchar("MASTER-WORKER", socket_server_worker);
    if(!master_terminado) log_warning(LOGGER_MASTER, "El servidor de master_worker termino inesperadamente.");
    return NULL;
}

/*----------------------------------------------------------------------------------------------------------------------------*/

int server_escuchar(char *server_name, int server_socket) {
    while (!master_terminado) {
        int cliente_socket = esperar_cliente(server_socket, LOGGER_MASTER);

        if (cliente_socket == -1) {
            log_warning(LOGGER_MASTER, "[%s] Error al aceptar conexión. Reintentando...", server_name);
            continue;
        }

        void* funcion;
        if(server_socket == socket_server_query) {
            funcion = procesar_conexion_query;
        } else if(server_socket == socket_server_worker) {
            funcion = procesar_conexion_worker;
        } else{
            log_error(LOGGER_MASTER, "SOCKET DESCONOCIDO");
        }

        pthread_t hilo_cliente;
        t_procesar_conexion_args *args = malloc(sizeof(t_procesar_conexion_args));
        if (!args) {
            log_error(LOGGER_MASTER, "[%s] Error al asignar memoria para las conexiones.", server_name);
            close(cliente_socket);
            continue;
        }

        args->log = LOGGER_MASTER;
        args->fd = cliente_socket;
        args->server_name = strdup(server_name);

        if (pthread_create(&hilo_cliente, NULL, funcion, (void*)args) != 0) {
            log_error(LOGGER_MASTER, "[%s] Error al crear hilo para cliente.", server_name);
            free(args->server_name);
            free(args);
            close(cliente_socket);
            continue;
        }

        pthread_detach(hilo_cliente);
        log_info(LOGGER_MASTER, "[%s] Hilo creado para procesar la conexión.", server_name);
    }
    return 0; // Este punto no se alcanza debido al ciclo infinito.
}

void* procesar_conexion_query(void* void_args) {
    t_procesar_conexion_args *args = (t_procesar_conexion_args *)void_args;
    int socket_cliente = args->fd;
    free(args->server_name);
    free(args);

    op_code cod;
    while(1) {
        ssize_t bytes_recibidos = recv(socket_cliente, &cod, sizeof(op_code), MSG_WAITALL);
        if (bytes_recibidos != sizeof(op_code)) {
            if(master_terminado) break;

            for (int i = 0; i < list_size(lista_queries); i++){
                t_query* desc = list_get(lista_queries,i);
                if(desc->socket == socket_cliente){
                    pthread_mutex_lock(&desc->mutex_query);
                    desc->estado = EXIT;
                    pthread_mutex_unlock(&desc->mutex_query);
                    enviar_finalizacion_query(desc->socket, 0);
                    log_info(LOGGER_MASTER, GREEN "## Se desconecta un Query Control. Se finaliza la Query <%d> con prioridad <%d>. Nivel multiprocesamiento <%d>", desc->qid, desc->prioridad, list_size(lista_workers));
                }
            }
            break;
        }

        switch(cod) {
            case HANDSHAKE_QUERY:
                t_handshake_query* handshake = recibir_handshake_query(socket_cliente);

                t_query* query_nueva = malloc(sizeof(t_query));
                query_nueva->estado = READY;
                query_nueva->prioridad = handshake->prioridad;
                query_nueva->path = strdup(handshake->query);
                query_nueva->qid = asignar_qid();
                query_nueva->pc = 0;
                query_nueva->socket = socket_cliente;
                query_nueva->cant_ejecuciones_actual = 0;
                pthread_mutex_init(&query_nueva->mutex_query, NULL);

                pthread_mutex_lock(&mutex_cola_ready);
                list_add(cola_ready, query_nueva);
                pthread_mutex_unlock(&mutex_cola_ready);

                log_info(LOGGER_MASTER, GREEN "## Se conecta un Query Control para ejecutar la Query <%s> con prioridad <%d> - Id asignado: <%d>. Nivel multiprocesamiento <%d>", handshake->query, handshake->prioridad, query_nueva->qid, list_size(lista_workers));

                enviar_handshake(socket_cliente, HANDSHAKE_MASTER);

                pthread_mutex_lock(&mutex_lista_queries);
                list_add(lista_queries, query_nueva);
                pthread_mutex_unlock(&mutex_lista_queries);

                if(strcmp(ALGORITMO_PLANIFICACION, "PRIORIDADES") == 0 && TIEMPO_AGING != 0) {
                    if(inicio_master) {
                        sem_wait(&sem_inicio);
                        empezar_temporizador_prioridad(query_nueva->qid);
                    } else if(!hay_workers_libres()) {
                        empezar_temporizador_prioridad(query_nueva->qid);
                    } else {
                        intentar_mover_a_execute();
                    }
                } else if(!inicio_master) {
                    intentar_mover_a_execute();
                }

                free(handshake->query);
                free(handshake);
                break;
            default:
                log_warning(LOGGER_MASTER, "Código de operación desconocido: %d", cod);
                break;
        }

    }
    return NULL;
}

void* procesar_conexion_worker(void* void_args) {
    t_procesar_conexion_args *args = (t_procesar_conexion_args *)void_args;
    int socket_cliente = args->fd;
    free(args->server_name);
    free(args);

    op_code cod;
    while(1) {
        ssize_t bytes_recibidos = recv(socket_cliente, &cod, sizeof(op_code), MSG_WAITALL);
        if (bytes_recibidos != sizeof(op_code)) {
            if(master_terminado) break;

            t_worker* worker_desconectado = NULL;
            pthread_mutex_lock(&mutex_lista_workers);
            for(int i = 0; i<list_size(lista_workers); i++){
                t_worker* w = list_get(lista_workers, i);
                if (w->socket == socket_cliente){
                    worker_desconectado = w; //identifico el worker desconectado
                    list_remove(lista_workers, i); // lo elimino de la lista de workers
                    log_info(LOGGER_MASTER, GREEN "## Se desconecta el Worker <%d> - Se finaliza la Query <%d> - Cantidad total de Workers: <%d>", worker_desconectado->id, worker_desconectado->qid_ejecutando, list_size(lista_workers));
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_lista_workers);

            
            pthread_mutex_lock(&mutex_cola_exec);
            if(!worker_desconectado->libre){ // si tiene query ejecutando la finalizo y aviso a qc
                for (int i = 0; i < list_size(cola_exec); i++){
                    t_query* q = list_get(cola_exec,i);
                    if(worker_desconectado->qid_ejecutando == q->qid) {
                        list_remove(cola_exec,i);
                        pthread_mutex_lock(&q->mutex_query);
                        q->estado = EXIT;
                        pthread_mutex_unlock(&q->mutex_query);
                        enviar_finalizacion_query(q->socket, 0);
                        break;
                    }
                }
            }
            pthread_mutex_unlock(&mutex_cola_exec);

            if(list_size(lista_workers) == 0) {
                terminar_master();
            }
            break;
        }

        switch(cod) {
            case HANDSHAKE_WORKER:
                int id = recibir_id(socket_cliente);

                t_worker* worker_nuevo = malloc(sizeof (t_worker));
                worker_nuevo->libre = true;
                worker_nuevo->id = id;
                worker_nuevo->socket = socket_cliente;
                pthread_mutex_init(&worker_nuevo->mutex_worker, NULL);

                enviar_handshake(socket_cliente, HANDSHAKE_MASTER);

                pthread_mutex_lock(&mutex_lista_workers);
                list_add(lista_workers, worker_nuevo);
                pthread_mutex_unlock(&mutex_lista_workers);

                log_info(LOGGER_MASTER, GREEN "## Se conecta el Worker <%d> - Cantidad total de Workers: <%d>" , id, list_size(lista_workers));
                if(!inicio_master) intentar_mover_a_execute();
                break;

            case FIN_QUERY:
                int id_query = recibir_id(socket_cliente);

                t_worker* worker_del_query;
                pthread_mutex_lock(&mutex_lista_workers);
                for(int i = 0; i<list_size(lista_workers); i++){
                    t_worker* act = list_get(lista_workers, i);
                    if (act->qid_ejecutando == id_query){
                        worker_del_query = act;
                        break;
                    }
                }
                pthread_mutex_unlock(&mutex_lista_workers);

                pthread_mutex_lock(&worker_del_query->mutex_worker);
                worker_del_query->libre = true;
                pthread_mutex_unlock(&worker_del_query->mutex_worker);

                log_info(LOGGER_MASTER, GREEN "## Se terminó la Query <%d> en el Worker <%d>", id_query, worker_del_query->id);

                t_query* query_finalizada;

                int resultado = pthread_mutex_trylock(&mutex_cola_exec);
                if(resultado == EBUSY) {
                    usleep(2000); // Esperar 2 ms antes de reintentar
                    for(int i = 0; i < list_size(cola_exec); i++){
                        t_query* act = list_get(cola_exec,i);
                        if(act->qid == id_query){
                            query_finalizada = act;
                            list_remove(cola_exec,i);
                            break;
                        }
                    }
                    pthread_mutex_unlock(&mutex_cola_exec);
                } else {
                    for(int i = 0; i < list_size(cola_exec); i++){
                        t_query* act = list_get(cola_exec,i);
                        if(act->qid == id_query){
                            query_finalizada = act;
                            list_remove(cola_exec,i);
                            break;
                        }
                    }
                    pthread_mutex_unlock(&mutex_cola_exec);
                }

                query_finalizada->estado = EXIT;
                enviar_finalizacion_query(query_finalizada->socket, 1);

                intentar_mover_a_execute();
                break;

            case ERROR_QUERY:
                uint32_t id_rotada = recibir_id(socket_cliente);

                t_worker* worker_rotado;
                pthread_mutex_lock(&mutex_lista_workers);
                for(int i = 0; i<list_size(lista_workers); i++){
                    t_worker* act_rotado = list_get(lista_workers, i);
                    if (act_rotado->qid_ejecutando == id_rotada){
                        worker_rotado = act_rotado;
                        break;
                    }
                }
                pthread_mutex_unlock(&mutex_lista_workers);

                pthread_mutex_lock(&worker_rotado->mutex_worker);
                worker_rotado->libre = true;
                pthread_mutex_unlock(&worker_rotado->mutex_worker);

                t_query* query_rotada;
                pthread_mutex_lock(&mutex_cola_exec);
                for(int i = 0; i < list_size(cola_exec); i++){
                    t_query* q_rot = list_get(cola_exec,i);
                    if (q_rot->qid == id_rotada) {
                        query_rotada = q_rot;
                        list_remove(cola_exec,i);
                        break;
                    }
                }
                pthread_mutex_unlock(&mutex_cola_exec);

                query_rotada->estado = EXIT;
                enviar_finalizacion_query(query_rotada->socket, 0);

                intentar_mover_a_execute();
                break;

            case INT_QUERY:
                t_query_desalojada* desalojada = recibir_query_desalojada(socket_cliente);
                for(int i=0; i < list_size(lista_queries); i++) {
                    t_query* q = list_get(lista_queries, i);
                    if(q->qid == desalojada->qid) {
                        if(q->estado == EXIT) {
                            list_remove(lista_queries, i);
                        } else {
                            q->pc = desalojada->pc;
                            sem_post(&sem_interrupcion);
                        }
                    }
                }
                free(desalojada);
                break;

            case LECTURA: //para cuando hagan el worker el read mem que lo mandan aca
                t_lectura* lectura = recibir_lectura(socket_cliente);
                t_worker* worker = NULL;

                //identifico el worker que lo hizo para el log
                pthread_mutex_lock(&mutex_lista_workers);
                for(int i = 0; i<list_size(lista_workers); i++){
                    t_worker* act = list_get(lista_workers, i);
                    if (act->socket == socket_cliente){
                        worker = act;
                    break;
                    }
                }
                pthread_mutex_unlock(&mutex_lista_workers);

                log_info(LOGGER_MASTER, GREEN "## Se envía un mensaje de lectura de la Query <%d> en el Worker <%d> al Query Control", lectura->qid, worker->id);

                //identifico la query de la lectura para el socket
                t_query* query = NULL;
                pthread_mutex_lock(&mutex_lista_queries);
                for(int i = 0; i<list_size(lista_queries); i++){
                    t_query* act = list_get(lista_queries, i);
                    if (act->qid == lectura->qid){
                        query = act; 
                    break;
                    }
                }
                pthread_mutex_unlock(&mutex_lista_queries);

                enviar_lectura_qc(query->socket, lectura);
                destruir_lectura(lectura);
                break;

            default:
                log_warning(LOGGER_MASTER, "Código de operación desconocido: %d", cod);
                break;
        }


    }
    return NULL;
}

uint32_t asignar_qid() {
    
    pthread_mutex_lock(&mutex_qid);
    uint32_t qid = contador_qids;
    contador_qids ++;
    pthread_mutex_unlock(&mutex_qid);

    return qid;
}

void se_murio_un_worker_xd(int socket_worker) {
    t_worker* morido = buscar_worker_x_socket(socket_worker);
    pthread_mutex_lock(&morido->mutex_worker);
    if(!morido->libre) {
        // Absolute cinema abz (Es declarativo el nombre)
        // Fecha creacion = 9/10/2025
        t_query* query_que_va_a_realizar_la_moricion_porque_se_desconecto_un_worker_que_dio_todo_de_si_en_la_batalla_por_los_recursos_del_sistema_pero_el_destino_en_forma_de_un_socket_cerrado_lo_abrazo_con_su_frio_timeout_y_ahora_su_proceso_padre_llora_desde_el_kernel_mientras_el_planificador_trata_de_entender_como_llegamos_a_esto_y_los_logs_registran_sus_ultimas_palabras_en_un_buffer_que_nunca_seria_flucheado_en_el_output_por_una_race_condition_demasiado_cruel_para_este_mundo_y_ahora_el_query_control_tiene_la_mision_de_notificar_a_los_demas_queries_para_que_sigan_su_rumbo_con_la_determinacion_de_quien_sabe_que_la_vida_de_un_thread_es_efimera_pero_su_stack_frame_perdurara_para_siempre_en_la_memoria_de_los_que_compilan_sin_warnings_xd = buscar_query_x_id(morido->qid_ejecutando);
        enviar_finalizacion_query(query_que_va_a_realizar_la_moricion_porque_se_desconecto_un_worker_que_dio_todo_de_si_en_la_batalla_por_los_recursos_del_sistema_pero_el_destino_en_forma_de_un_socket_cerrado_lo_abrazo_con_su_frio_timeout_y_ahora_su_proceso_padre_llora_desde_el_kernel_mientras_el_planificador_trata_de_entender_como_llegamos_a_esto_y_los_logs_registran_sus_ultimas_palabras_en_un_buffer_que_nunca_seria_flucheado_en_el_output_por_una_race_condition_demasiado_cruel_para_este_mundo_y_ahora_el_query_control_tiene_la_mision_de_notificar_a_los_demas_queries_para_que_sigan_su_rumbo_con_la_determinacion_de_quien_sabe_que_la_vida_de_un_thread_es_efimera_pero_su_stack_frame_perdurara_para_siempre_en_la_memoria_de_los_que_compilan_sin_warnings_xd->socket, 0);
        m_w(morido); // Matar worker (Este no es declarativo)
    }
}

// Matar worker abreviado
void m_w(t_worker* w1) { 
    pthread_mutex_lock(&mutex_lista_workers);
    for(int i=0; i < list_size(lista_workers); i++) {
        t_worker* w2 = list_get(lista_workers, i);
        if(w2->id == w1->id) {
            list_remove(lista_workers, i);
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_workers);

    pthread_mutex_destroy(&w1->mutex_worker);
    close(w1->socket);
    free(w1);
}

void destruir_lectura(t_lectura* lec) {
    if (!lec) return;
    free(lec->file);
    free(lec->tag);
    free(lec->contenido);
    free(lec);
}

void destruir_semaforos_y_mutexes() {
    pthread_mutex_destroy(&mutex_qid);
    pthread_mutex_destroy(&mutex_cola_ready);
    pthread_mutex_destroy(&mutex_cola_exec);
    pthread_mutex_destroy(&mutex_lista_queries);
    pthread_mutex_destroy(&mutex_lista_workers);
    pthread_mutex_destroy(&mutex_interrupcion);

    sem_destroy(&sem_interrupcion);
    sem_destroy(&sem_inicio);

    log_info(LOGGER_MASTER, "Se destruyeron semáforos y mutexes.");
}

void limpiar_y_destruir_listas() {
    for(int i = 0; i < list_size(lista_queries); i++) {
        t_query* q = list_get(lista_queries, i);
        if(q->estado != EXIT) enviar_finalizacion_query(q->socket, 0);
        pthread_mutex_destroy(&q->mutex_query);
        free(q->path);
        free(q);
    }
    list_destroy(lista_queries);

    for(int j = 0; j < list_size(lista_workers); j++) {
        t_worker* w = list_get(lista_workers, j);
        pthread_mutex_destroy(&w->mutex_worker);
        free(w);
    }
    list_destroy(lista_workers);

    log_info(LOGGER_MASTER, "Se limpiaron y destruyeron las listas.");
}

void limpiar_y_destruir_colas() {
    if(list_size(cola_ready) > 0) {
        for(int i = 0; i < list_size(cola_ready); i++) {
            t_query* q = list_get(cola_ready, i);
            if(q != NULL) {
                free(q->path);
                pthread_mutex_destroy(&q->mutex_query);
                free(q);
            }
        }
    }
    list_destroy(cola_ready);

    if(list_size(cola_exec) > 0) {
        for(int j = 0; j < list_size(cola_exec); j++) {
            t_query* q = list_get(cola_exec, j);
            if(q != NULL) {
                free(q->path);
                pthread_mutex_destroy(&q->mutex_query);
                free(q);
            }
        }
    }
    list_destroy(cola_exec);

    log_info(LOGGER_MASTER, "Se limpiaron y destruyeron las colas.");
}

void terminar_master(){ 
    log_info(LOGGER_MASTER, "Terminando el Master...");

    // Cerrar los sockets de servidores
    close(socket_server_query);
    close(socket_server_worker);

    // Destruir estructuras de datos
    destruir_semaforos_y_mutexes();
    limpiar_y_destruir_listas();
    limpiar_y_destruir_colas();

    // Liberar recursos finales
    config_destroy(CONFIG_MASTER);
    log_destroy(LOGGER_MASTER); 

    exit(EXIT_SUCCESS);
}

// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡯⠟⠛⠋⠉⠉⠉⠉⠉⠙⠛⠓⠿⠿⣟⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡯⠞⠋⢁⡀⠤⠀⠒⠀⠀⠀⠐⠒⠠⢀⠢⠀⠀⠀⠉⠛⢿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⡿⣿⠽⠛⠃⣀⠔⠉⠀⠀⠀⠀⢀⣀⣀⣤⣤⠤⠤⠄⠈⠀⠑⢀⡀⠀⠀⠈⠙⠿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⠿⠛⠿⠛⠃⠀⠀⡁⠁⠀⢀⣠⣴⣾⡿⠛⠉⠁⠀⠀⠀⠀⣀⢴⠤⢄⡀⠀⠀⠀⠀⠀⠀⠈⠻⠟⢿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⡿⡿⢦⠀⠀⠀⠀⠄⠀⠀⠀⠀⢀⣴⣿⣫⠤⠔⠚⠛⠒⠒⠚⠛⠯⠙⠢⡕⠈⠢⠀⠀⠀⠀⠀⠀⠀⠀⢿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣷⡇⠘⡄⠀⠀⠈⠀⠀⠀⠠⢴⡾⠛⠁⠀⠀⠀⠀⠂⠀⠀⠀⠀⠀⠀⠀⠸⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠻⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⡇⠄⠚⠦⢀⣀⣧⠤⠔⠒⠛⣉⣉⣉⣉⣉⣉⣉⡁⢻⣦⡀⠀⠀⠄⣴⠇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠹⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⡿⠁⢀⠤⠒⣉⡥⠴⠖⢛⡯⣍⠉⢉⠤⢤⡀⢀⠬⣍⢉⠿⢿⣦⡀⠈⢻⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠹⣿⣿⣿⣿⣿⣿⣿⣿
// ⡇⠠⣡⢴⡟⠓⠦⡀⣰⠃⠀⠈⠳⠁⠀⠀⠻⠃⠀⠘⠋⠀⠀⠷⠓⡀⠀⠂⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢿⣿⣿⣿⣿⣿⣿⣿
// ⣷⣾⠣⡾⠀⠀⠀⠈⠁⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠘⢄⠀⢀⠀⠀⠀⠀⠀⠀⠆⠘⡄⠀⠀⠀⠀⢸⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⠀⠠⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⠀⠀⠀⠀⠀⡀⠀⢀⠀⣀⣼⣆⠈⢧⡀⠀⠀⠀⠀⠸⠀⢹⡀⠀⠀⠀⠸⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣇⠀⠀⠀⢀⣀⢠⠤⠐⠶⠂⠐⠒⠈⢹⣶⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣆⠈⢗⠀⠀⠀⠀⠀⣇⠀⢇⠀⠀⠀⠀⡷⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣷⣄⣌⠀⠀⠀⠀⠀⣀⣀⣤⣄⣤⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣆⠈⢆⠀⠀⠀⠀⢸⠀⠘⠀⠀⠀⠀⣁⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣷⡿⡿⠿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣆⠈⢾⡄⠀⠀⠘⡇⠀⠀⠀⠀⢰⣷⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⡀⠹⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣦⠈⠇⠀⠀⠀⣧⠀⠀⠀⠀⣸⣻⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣷⠀⢻⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠿⢿⣿⣿⣧⠀⠄⠀⠀⢠⠀⠀⢰⣠⣯⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣇⠀⢻⣿⣿⣿⢿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠟⠛⠃⠀⠀⠀⠉⢻⣿⠀⠀⠀⠀⢸⠀⠀⣼⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⡿⣠⠴⠟⢋⡁⠾⠿⠋⠙⠻⠋⠉⠉⠉⠀⠀⠀⠀⠀⢠⣀⣀⣠⠏⠀⡸⠀⠀⢸⠀⣰⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⢱⠃⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠈⡖⠤⣤⣀⣼⡷⠞⢁⣠⣾⠃⠀⠀⣼⣾⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣗⡇⠀⣀⠀⠀⠀⠀⠀⢀⡀⠀⠀⣤⣀⠀⣰⣡⣴⠖⠻⣕⠀⢺⠻⠊⠁⠀⣠⣾⣯⣾⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⠘⢧⡴⠛⣆⣠⠖⢄⣀⣞⣉⣲⡾⠵⠚⠋⠉⠐⠈⠀⠉⠛⠓⠀⠀⠒⠒⠿⠹⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣷⣄⡉⠛⠛⠛⢛⣛⣉⣩⣥⡄⠒⠂⠀⠀⠀⠁⠉⠀⢀⣠⣌⣷⣖⣤⣄⣀⠘⠻⣻⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣯⣭⣭⣭⣿⣿⣻⣿⣷⣷⣷⣶⣶⣶⣶⣺⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣵⣆⣬⣘⣻⢿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣷⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣷⣭⣛⣿
