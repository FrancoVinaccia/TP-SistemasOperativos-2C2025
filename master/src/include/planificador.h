#ifndef PLANIFICADOR_H_
#define PLANIFICADOR_H_

bool verificar_colas();
t_query* obtener_query_por_algoritmo();
t_query* obtener_proceso_fifo();
t_query* obtener_proceso_prioridades();
void ejecutar_query(t_worker* ,t_query* );
void intentar_mover_a_execute();

#endif 