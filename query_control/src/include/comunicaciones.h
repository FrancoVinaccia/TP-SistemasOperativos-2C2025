#ifndef COMUNICACIONES_H_
#define COMUNICACIONES_H_

void enviar_handshake_query(int);

// ------------------------------------

t_lectura* recibir_lectura(int);
t_lectura* deserializar_lectura(t_buffer*);

#endif /* COMUNICACIONES_H_ */