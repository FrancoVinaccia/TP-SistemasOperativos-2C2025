#ifndef COMUNICACIONES_H_
#define COMUNICACIONES_H_

void enviar_query_worker(int, t_query*);
void enviar_finalizacion_query(int, int);
void enviar_lectura_qc(int , t_lectura*);
void enviar_interrupcion(int, uint32_t);

t_handshake_query* recibir_handshake_query(int);
t_handshake_query* deserializar_handshake_query(t_buffer*);
int recibir_id_worker(int);
t_query_desalojada* recibir_query_desalojada(int);
t_query_desalojada* deserializar_query_desalojada(t_buffer*);
t_lectura* recibir_lectura(int );
t_lectura* deserializar_lectura(t_buffer* );

#endif /* COMUNICACIONES_H_ */