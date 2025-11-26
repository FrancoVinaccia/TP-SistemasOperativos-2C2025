#ifndef PLANIFICADORH
#define PLANIFICADORH

bool verificar_colas();
bool hay_workers_libres();
t_worker* obtener_worker_qid(uint32_t);
t_query* obtener_query_por_algoritmo();
t_query* obtener_proceso_fifo();
t_query* obtener_proceso_prioridades();
void ejecutar_query(t_worker* ,t_query* );
void intentar_mover_a_execute();
t_worker* buscar_worker_x_socket(int);
t_query* buscar_query_x_id(uint32_t);

t_query* query_menor_prioridad();
t_query* query_menor_prioridad_exec();
t_query* query_menor_prioridad_ready();
void empezar_temporizador_prioridad(uint32_t);
void* ejecutar_temporizador(void*);

#endif