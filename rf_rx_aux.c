#include "rf_rx_aux.h"

/*
 * Mira si los datos recibidos por RF se corresponden con algun mando almacenado
 * Si hay alguna coincidencia se guarda en la variable ButtonMatch[] y la
 * funcion devuelve TRUE
 * Utiliza los valores de la variable "Recibido" para comparar
 * Ocupa:
 * -Direcciones: x ROM
 * -1 Canal: 79 ROM
 * -4 Canales: x ROM
 */
short AnalizarRF(void){
short Match = FALSE;	//indica si hubo alguna coincidencia
	
	//ApagarRF();			//apago RF para que no interfieran las interrupciones
	
#ifdef GRABAR_DIRECCIONES
//mandos de 20 bits de direccion + 4 bits de datos (4 canales ev1527)
#if RF_ADDR_BITS == 20
	#error "Sin implementar aun"
	int32 addr = ;	// 20 bits de direccion
	int8 data = Recibido.Ch4.Dat;	// 4 bits de datos
//mandos de 16 bits de direccion + 8 bits de datos (4/8 canales)
#elif RF_ADDR_BITS == 16
	int16 addr = Recibido.Gen.Addr;	// 16 bits de direccion
    int8 data = Recibido.Gen.Dat;	// 8 bits de datos
//mandos de 12 bits de direccion + 12 bits de datos (6 canales)
#elif RF_ADDR_BITS == 12
	int16 addr = make16(Recibido.Ch6.AddrHi, Recibido.Ch6.AddrLo);		// 12 bits de direccion
	int16 data = ((int16)Recibido.Ch6.DatHi << 4) | Recibido.Ch6.DatLo;	// 12 bits de datos
#endif

	/* comprueba si la direccion recibida coincide con algun mando */
	//recorre los mandos
	for(int m = 0; m < NUM_MANDOS_RF; m++){		
		//printf("Rcv: 0x%04LX / Masked: 0x%04LX / Mem: 0x%04LX\r\n", Recibido.Gen.Addr, Recibido.Gen.Addr & RF_ADDR_MASK;, MemRF[m].Addr);
		if((MemRF[m].Addr != RF_ADDR_VACIA) && (addr == MemRF[m].Addr)){
			ButtonMatch[m] = 0;	//borro previas recepciones

#if RF_ADDR_BITS == 16
            // Mando de 4/8 canales (8 bits de datos)
            // Los codigos de los mandos de 4 y de 8 canales se solapan (0x03, 0x0C,
            // 0x30 y 0xC0 estan en los dos), asi que hay que elegir la tabla:
            // por defecto 4 canales; con RF_MANDO_8CH, 8 canales.
            switch (data) {
#ifdef RF_MANDO_8CH
                case BTN_8CH_1: bit_set(ButtonMatch[m], 0); break;
                case BTN_8CH_2: bit_set(ButtonMatch[m], 1); break;
                case BTN_8CH_3: bit_set(ButtonMatch[m], 2); break;
                case BTN_8CH_4: bit_set(ButtonMatch[m], 3); break;
                case BTN_8CH_5: bit_set(ButtonMatch[m], 4); break;
                case BTN_8CH_6: bit_set(ButtonMatch[m], 5); break;
                case BTN_8CH_7: bit_set(ButtonMatch[m], 6); break;
                case BTN_8CH_8: bit_set(ButtonMatch[m], 7); break;
#else
                case BTN_4CH_D0: bit_set(ButtonMatch[m], 0); break;
                case BTN_4CH_D1: bit_set(ButtonMatch[m], 1); break;
                case BTN_4CH_D2: bit_set(ButtonMatch[m], 2); break;
                case BTN_4CH_D3: bit_set(ButtonMatch[m], 3); break;
#endif
                default: break;
            }
#elif RF_ADDR_BITS == 12
            // Mando de 6 canales (12 bits dirección + 12 bits de datos)
            switch (data) {
				case BTN_6CH_D0: bit_set(ButtonMatch[m], 0); break;
				case BTN_6CH_D1: bit_set(ButtonMatch[m], 1); break;
				case BTN_6CH_D2: bit_set(ButtonMatch[m], 2); break;
				case BTN_6CH_D3: bit_set(ButtonMatch[m], 3); break;
				case BTN_6CH_D4: bit_set(ButtonMatch[m], 4); break;
				case BTN_6CH_D5: bit_set(ButtonMatch[m], 5); break;
				default: break;
			}
#else
            // si RF_ADDR_BITS es distinto, ajusta según protocolo
			#error "Sin implementar aun"
#endif

			Match = TRUE;
		}
	}

	RFmantenido = Match;
	
	if(Match == TRUE){
		RestartRFmantenido();
	}

	return(Match);
#else

	//printf("\r\nR : 0x %08LX\r\n", Recibido.Completo);
	
	/* comprueba si la direccion recibida coincide con algun mando */
	//recorre los mandos
	for(int m = 0; m < NUM_MANDOS_RF; m++){
		ButtonMatch[m] = 0;	//borro previas recepciones
		
	//cuando solo hay un canal podemos optimizar el codigo
	#if NUM_CANALES_RF == 1
		//printf("M%u: ", m);
		//printf("0x %08LX\r\n", MemRF[m][0].Completo);
		
		if((MemRF[m][0].Completo != RF_MEM_VACIA) && (Recibido.Completo == MemRF[m][0].Completo)){
			bit_set(ButtonMatch[m], 0);	//marco el canal 1 de cada mando que se haya presionado
			Match = TRUE;
			/*printf("Y\r\n");
		}
		else{
			printf("N\r\n");*/
		}
	#else
		//recorre los canales
		for(int c = 0; c < NUM_CANALES_RF; c++){
			if((MemRF[m][c].Completo != RF_MEM_VACIA) && (Recibido.Completo == MemRF[m][c].Completo)){
				bit_set(ButtonMatch[m], c);	//marco cada canal de cada mando que se haya presionado
				Match = TRUE;
			}
		}
	#endif
	}
	
	RFmantenido = Match;
	
	if(Match == TRUE){
		RestartRFmantenido();
	}
	
	//EncenderRF();	//vuelvo a enceder RF
	return(Match);
#endif
}

/*
 * Mira si los datos recibidos por RF se corresponden con algun mando almacenado
 * Si hay alguna coincidencia se guarda en la variable ButtonMatch[] y la
 * funcion devuelve TRUE
 * Hay que pasarle una trama de datos para analizar
 * Ej: AnalizarRF(&Recibido);
 * Ocupa:
 * -Direcciones: x ROM
 * -1 Canal: 96 ROM
 * -4 Canales: x ROM
 */
short AnalizarRF(rfRemote* DatosRF){
short Match = FALSE;	//indica si hubo alguna coincidencia
	
	//ApagarRF();			//apago RF para que no interfieran las interrupciones
	
#ifdef GRABAR_DIRECCIONES
	#warning "Comprobar"
	
	/* comprueba si la direccion recibida coincide con algun mando */
	//recorre los mandos
	for(int m = 0; m < NUM_MANDOS_RF; m++){		
		//printf("Rcv: 0x%04LX / Masked: 0x%04LX / Mem: 0x%04LX\r\n", DatosRF->Gen.Addr, DatosRF->Gen.Addr & RF_ADDR_MASK;, MemRF[m].Addr);
		if((MemRF[m].Addr != RF_ADDR_VACIA) && ((DatosRF->Gen.Addr & RF_ADDR_MASK) == MemRF[m].Addr)){
			Match = TRUE;
		}
	}

	RFmantenido = Match;
	
	if(Match == TRUE){
		RestartRFmantenido();
	}

	return(Match);
#else
	
	/* comprueba si la direccion recibida coincide con algun mando */
	//recorre los mandos
	for(int m = 0; m < NUM_MANDOS_RF; m++){
		ButtonMatch[m] = 0;	//borro previas recepciones
		
	//cuando solo hay un canal podemos optimizar el codigo
	#if NUM_CANALES_RF == 1
		if((MemRF[m][0].Completo != RF_MEM_VACIA) && (DatosRF->Completo == MemRF[m][0].Completo)){
			bit_set(ButtonMatch[m], 0);	//marco el canal 1 de cada mando que se haya presionado
			Match = TRUE;
		}
	#else
		//recorre los canales
		for(int c = 0; c < NUM_CANALES_RF; c++){
			if((MemRF[m][c].Completo != RF_MEM_VACIA) && (DatosRF->Completo == MemRF[m][c].Completo)){
				bit_set(ButtonMatch[m], c);	//marco cada canal de cada mando que se haya presionado
				Match = TRUE;
			}
		}
	#endif
	}
	
	RFmantenido = Match;
	
	if(Match == TRUE){
		RestartRFmantenido();
	}

	//EncenderRF();	//vuelvo a enceder RF
	return(Match);
#endif
}

/*
 * Detecta si hay un flanco en RFmantenido
 * Llamar a esta funcion constantemente para detectar cuando se comienza y
 * termina de presionar un boton del mando a distancia.
 * Si no hay flanco devuelve FALSE
 * Si hay flanco ascendente devuelve MANTENIDO_RISING
 * Si hay flanco descendente devuelve MANTENIDO_FALLING
 */
int8 FlancoMantenido(void){
	//se ha comenzado a pulsar
	if (RFmantenido && !prevRFmantenido) {
		prevRFmantenido = RFmantenido;	// actualizamos el estado anterior
		return(MANTENIDO_RISING);
	}
	//se ha dejado de pulsar
	else if (!RFmantenido && prevRFmantenido) {
		prevRFmantenido = RFmantenido;	// actualizamos el estado anterior
		return(MANTENIDO_FALLING);
	}
	//no hay cambio
	else{
		prevRFmantenido = RFmantenido;	// actualizamos el estado anterior
		return(FALSE);
	}
}

/*
 * Graba los 3 bytes del mando recibido en la memoria EEPROM.
 * La foma de grabar es como una pila FIFO. Primero se desplazan las memorias
 * ya guardadas una posicion hacia atras, y luego se graba el mando recibido
 * en la primera posicion. Asi la ultima se pierde.
 * Suponiendo: NUM_MANDOS_RF=3, NUM_CANALES_RF=1, POS_MEM_MANDOS_START=0
 * 5>8, 4>7, 3>6, 2>5, 1>4, 0>3
 *      _____
 *    _|___  v_____
 *  _|_|_  v_|___  v
 * | | | v_|_|_  v  
 * | | | | | | v    
 * 0 1 2 3 4 5 6 7 8
*/

/*
 * Esta funcion toma los datos a grabar de la variable Recibido.
 * Graba direcciones: x de ROM
 * Graba mandos: 131 de ROM
 */
void GrabarMando(void){
	disable_interrupts(GLOBAL);	//no quiero que nada interrumpa la grabacion
	
	MoverBloque(LAST_POS_TO_MOVE, FIRST_POS_TO_MOVE, POS_TO_JUMP);
	
#ifdef GRABAR_DIRECCIONES
	long addr = (Recibido.Gen.Addr & RF_ADDR_MASK);
	
	//graba la direccion recibida en la primera posicion (2 bytes)
	write_eeprom(POS_MEM_MANDOS_START_RF + RF_ADDR_LO, addr);		//AddrLo
	write_eeprom(POS_MEM_MANDOS_START_RF + RF_ADDR_HI, addr>>8);	//AddrHi
#else
	//graba el canal recibido en la primera posicion (3 bytes)
	write_eeprom(POS_MEM_MANDOS_START_RF + RF_BYTE_LO, Recibido.Bytes.Lo);	//Ch4.AddrLo
	write_eeprom(POS_MEM_MANDOS_START_RF + RF_BYTE_MI, Recibido.Bytes.Mi);	//Ch4.AddrHi
	write_eeprom(POS_MEM_MANDOS_START_RF + RF_BYTE_HI, Recibido.Bytes.Hi);	//Ch4.Dat
#endif
	
	enable_interrupts(GLOBAL);
	RF_Resync();	//pueden haberse perdido flancos mientras se grababa
}

/*
 * Misma funcion que la de arriba, pero a esta hay que pasarle los valores a
 * grabar en la EEPROM. Es menos eficiente.
 * Se llama asi: GrabarMando(&Recibido);
 * Graba direcciones: x de ROM
 * Graba mandos: 156 de ROM
 */
void GrabarMando(rfRemote* DatosRF){
	disable_interrupts(GLOBAL);	//no quiero que nada interrumpa la grabacion
	
	MoverBloque(LAST_POS_TO_MOVE, FIRST_POS_TO_MOVE, POS_TO_JUMP);
	
#ifdef GRABAR_DIRECCIONES
#warning "Comprobar"
	long addr = (DatosRF->Gen.Addr & RF_ADDR_MASK);
	
	//graba la direccion recibida en la primera posicion (2 bytes)
	write_eeprom(POS_MEM_MANDOS_START_RF + RF_ADDR_LO, addr);		//AddrLo
	write_eeprom(POS_MEM_MANDOS_START_RF + RF_ADDR_HI, addr>>8);	//AddrHi
#else
	//graba el canal recibido en la primera posicion (3 bytes)
	write_eeprom(POS_MEM_MANDOS_START_RF + RF_BYTE_LO, DatosRF->Bytes.Lo);	//Ch4.AddrLo
	write_eeprom(POS_MEM_MANDOS_START_RF + RF_BYTE_MI, DatosRF->Bytes.Mi);	//Ch4.AddrHi
	write_eeprom(POS_MEM_MANDOS_START_RF + RF_BYTE_HI, DatosRF->Bytes.Hi);	//Ch4.Dat
#endif
	
	enable_interrupts(GLOBAL);
	RF_Resync();	//pueden haberse perdido flancos mientras se grababa
}

/*
 * Graba al mismo tiempo un mando en bloque (NUM_CANALES_RF * canales a la vez)
 * Los valores almacenados son los que hay en MandoVirtual[]
 * Ocupa: 215 ROM
 */
#ifdef GRABAR_CANALES
#if NUM_CANALES_RF > 1
void GrabarBloqueMandos(void){
	disable_interrupts(GLOBAL);	//no quiero que nada interrumpa la grabacion
	
	MoverBloque(LAST_POS_TO_MOVE, FIRST_POS_TO_MOVE, POS_TO_JUMP);
	
	int x, start;
	
	for(x = 0; x < NUM_CANALES_RF; x++){
		//graba el mando recibido (3 bytes)
		start = POS_MEM_MANDOS_START_RF + (x * RF_SAVE_BYTES);
		write_eeprom(start + RF_BYTE_LO, MandoVirtual[x].Bytes.Lo);	//Ch4.AddrLo
		write_eeprom(start + RF_BYTE_MI, MandoVirtual[x].Bytes.Mi);	//Ch4.AddrHi
		write_eeprom(start + RF_BYTE_HI, MandoVirtual[x].Bytes.Hi);	//Ch4.Dat
	}
	
	enable_interrupts(GLOBAL);
	RF_Resync();	//pueden haberse perdido flancos mientras se grababa
}

/*
 * Graba al mismo tiempo un mando en bloque (NUM_CANALES_RF * canales a la vez)
 * Se llama asi: GrabarBloqueMandos(&MandoVirtual[0]);
 * Ocupa: 240 ROM
 */
void GrabarBloqueMandos(rfRemote* DatosRF){
// https://stackoverflow.com/questions/13730786/c-pass-int-array-pointer-as-parameter-into-a-function
// El nombre de un array hace referencia a la primera direccion de ese array = &array[0], pero aqui no funciona
	disable_interrupts(GLOBAL);	//no quiero que nada interrumpa la grabacion
	
	MoverBloque(LAST_POS_TO_MOVE, FIRST_POS_TO_MOVE, POS_TO_JUMP);
	
	int x, start;
	
	for(x = 0; x < NUM_CANALES_RF; x++){
		//graba el mando recibido (3 bytes)
		start = POS_MEM_MANDOS_START_RF + (x * RF_SAVE_BYTES);
		write_eeprom(start + RF_BYTE_LO, DatosRF[x].Bytes.Lo);	//Ch4.AddrLo
		write_eeprom(start + RF_BYTE_MI, DatosRF[x].Bytes.Mi);	//Ch4.AddrHi
		write_eeprom(start + RF_BYTE_HI, DatosRF[x].Bytes.Hi);	//Ch4.Dat
	}
	
	enable_interrupts(GLOBAL);
	RF_Resync();	//pueden haberse perdido flancos mientras se grababa
}
#endif
#endif

/*
 * Lee los mandos de la EEPROM y los almacena en MemRF[]
 * Devuelve TRUE si hay algun mando configurado
 * Uso de ROM:
 * Lee direcciones: x de ROM
 * Lee mandos de 1CH: 192 de ROM
 * Lee mandos de > 1CH: 254 de ROM
 */
short LeerMandos(void){
	short Mando = FALSE;
	int PosBase = 0;
	int x;
	
	disable_interrupts(GLOBAL);	//no quiero que nada interrumpa la lectura
	
//lee los mandos
#ifdef GRABAR_DIRECCIONES
	for(x = 0; x<NUM_MANDOS_RF; x++){
		PosBase = POS_MEM_MANDOS_START_RF + (x*POS_TO_JUMP);
		MemRF[x].AddrLo = read_eeprom(PosBase + RF_ADDR_LO);
		MemRF[x].AddrHi = read_eeprom(PosBase + RF_ADDR_HI);

		//si la direccion leida es diferente a 0xFFFF quiere decir que hay algo grabado
		if((MemRF[x].Addr != 0) && (MemRF[x].Addr != 0xFFFF)){
			Mando = TRUE;
		}
	}
#else
	//optimizado para mandos de 1CH
	#if NUM_CANALES_RF == 1
	for(x = 0; x<NUM_MANDOS_RF; x++){
		PosBase = POS_MEM_MANDOS_START_RF + (x*POS_TO_JUMP);

		MemRF[x][0].Completo = 0;
		MemRF[x][0].Bytes.Lo = read_eeprom(PosBase + RF_BYTE_LO);
		MemRF[x][0].Bytes.Mi = read_eeprom(PosBase + RF_BYTE_MI);
		MemRF[x][0].Bytes.Hi = read_eeprom(PosBase + RF_BYTE_HI);

		//si el mando leido es diferente a 0xFFFFFF quiere decir que hay algo grabado
		if((MemRF[x][0].Completo != 0) && (MemRF[x][0].Completo != 0xFFFFFF)){
			Mando = TRUE;
		}
	}
	//para mandos de mas de 1CH
	#else
	for(x = 0; x<NUM_MANDOS_RF; x++){
		for(int y = 0; y<NUM_CANALES_RF; y++){
			PosBase = POS_MEM_MANDOS_START_RF + (x*POS_TO_JUMP) + (y*RF_SAVE_BYTES);
			
			MemRF[x][y].Completo = 0;
			MemRF[x][y].Bytes.Lo = read_eeprom(PosBase + RF_BYTE_LO);
			MemRF[x][y].Bytes.Mi = read_eeprom(PosBase + RF_BYTE_MI);
			MemRF[x][y].Bytes.Hi = read_eeprom(PosBase + RF_BYTE_HI);
			
			//si el mando leido es diferente a 0xFFFFFF quiere decir que hay algo grabado
			if((MemRF[x][y].Completo != 0) && (MemRF[x][y].Completo != 0xFFFFFF)){
				Mando = TRUE;
			}
		}
	}
	#endif
#endif
	
	enable_interrupts(GLOBAL);
	
	return(Mando);
}

/*
 * Borra todos los mandos sincronizados
 * Ocupa 37 de ROM
 */
void BorrarMandos(void){
	disable_interrupts(GLOBAL);
	
	for(int x = POS_MEM_MANDOS_START_RF; x <= POS_MEM_MANDOS_END_RF; x++){
		write_eeprom(x, 0xFF);
	}
	
	enable_interrupts(GLOBAL);
	RF_Resync();	//pueden haberse perdido flancos mientras se grababa
}

/*
 * Mueve un rango de valores de la EEPROM x posiciones hacia adelante
 * from: desde que posicion mover (inclusive)
 * to: hasta que posicion mover (inclusive)
 * offset: cuantas posiciones la mueve
 */
void MoverBloque(int from, int to, int offset){
int v;
	//se llama con las interrupciones ya desactivadas: no las reactiva (E3)
	for(int x = to; (x >= from) && (x <= to); x--){
		v = read_eeprom(x);
		if(read_eeprom(x+offset) != v)		//solo graba lo que cambia: ~4 ms menos por byte igual
			write_eeprom(x+offset, v);
	}
}

#if definedinc(STDOUT)
/*
 * Muestra los mandos grabados en memoria
 */
void PrintMem(void){
int PosBase = 0;

	printf("\r\n - MANDOS ALMACENADOS - \r\n");
			
	#ifdef GRABAR_DIRECCIONES
	for(int x = 0; x<NUM_MANDOS_RF; x++){
		int PosBase = POS_MEM_MANDOS_START_RF + (x*POS_TO_JUMP);
		
		printf("%02u: 0x %02X %02X\r\n", PosBase, read_eeprom(PosBase + RF_ADDR_HI), read_eeprom(PosBase + RF_ADDR_LO));
		//printf("%02u: 0x %02X %02X\r\n", PosBase, MemRF[x].AddrHi, MemRF[x].AddrLo);
	}
	#else
	#warning "Comprobar"
	#if NUM_CANALES_RF == 1
	for(int x = 0; x<NUM_MANDOS_RF; x++){
		PosBase = POS_MEM_MANDOS_START_RF + (x*POS_TO_JUMP);

		printf("%02u: 0x %02X %02X %02X\r\n", PosBase, read_eeprom(PosBase + RF_BYTE_HI), read_eeprom(PosBase + RF_BYTE_MI), read_eeprom(PosBase + RF_BYTE_LO));
		//printf("%02u: 0x %02X %02X %02X\r\n", PosBase, MemRF[x][0].Bytes.Hi, MemRF[x][0].Bytes.Mi, MemRF[x][0].Bytes.Lo);
	}
	#else
	#warning "Comprobar"
	for(int x = 0; x<NUM_MANDOS_RF; x++){
		
		printf("Mem %02u:", x+1);
		
		for(int y = 0; y<NUM_CANALES_RF; y++){
			PosBase = POS_MEM_MANDOS_START_RF + (x*POS_TO_JUMP) + (y*RF_SAVE_BYTES);
			
			printf(" | CH%02u: 0x %02X %02X %02X", y+1, read_eeprom(PosBase + RF_BYTE_HI), read_eeprom(PosBase + RF_BYTE_MI), read_eeprom(PosBase + RF_BYTE_LO));
		}
		
		printf(" |\r\n");
	}
	#endif
	#endif
	printf("\r\n");
}
#endif