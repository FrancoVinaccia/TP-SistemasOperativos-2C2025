#ifndef COMUNICACIONES_H_
#define COMUNICACIONES_H_

void enviar_query_worker(int, t_query*);
void enviar_finalizacion_query(int, int);

t_handshake_query* recibir_handshake_query(int);
t_handshake_query* deserializar_handshake_query(t_buffer*);
int recibir_id_worker(int socket);

#endif /* COMUNICACIONES_H_ */