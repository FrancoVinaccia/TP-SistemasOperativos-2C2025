#ifndef PLANIFICADOR_H_
#define PLANIFICADOR_H_

bool verificar_colas();
t_query* obtener_query_por_algoritmo();
t_query* obtener_proceso_fifo();
t_query* obtener_proceso_prioridades();
void ejecutar_query(t_worker* ,t_query* );
void intentar_mover_a_execute();
t_worker* buscar_worker_x_socket(int);
t_query* buscar_query_x_id(uint32_t);

#endif 