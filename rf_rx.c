#include "rf_rx.h"

// --- INT EXT ---
#INT_EXT
void EXT_isr(void){
	TmrVal = GET_TIMER_VAL;	//obtenemos el tiempo desde la ultima interrupcion
	 
	CountedCycles = Cycles;	//guardamos las vueltas que dio el timer

	//flanco ascendente -> comenzamos a contar
	// __↑̅ ̅ |__
	if(INTEDG == RISING){
		SET_TIMER_VAL(0);	//reset timer
		Cycles = 0;			//reset cycles
	}
	
#ifdef RF_RX_FIFO
	//cola de flancos: el lazo principal puede tardar en llamar a DataReady()
	if(RfFifoN < RF_FIFO_SIZE){
	#ifdef RF_RX_TIMER0
		if(CountedCycles > 255)
			RfFifoT[RfFifoIn] = 0xFFFF;		//pulso de mas de 65535 ticks: se satura
		else
			RfFifoT[RfFifoIn] = make16((int8)CountedCycles, TmrVal);
	#else
		RfFifoT[RfFifoIn] = TmrVal;
	#endif
		RfFifoE[RfFifoIn] = INTEDG;			//flanco que acaba de llegar
		RfFifoIn = (RfFifoIn + 1) & (RF_FIFO_SIZE - 1);
		RfFifoN++;
	}
	else{
		RfFifoOvf = TRUE;					//cola llena: se pierde el flanco
	}
#else
	flagPulse = TRUE;
#endif
	INTEDG = !INTEDG;	//invertimos el flanco de interrupcion
}


#ifdef RF_RX_TIMER0
#INT_TIMER0	//Timer0 overflow interrupt
#else
#INT_TIMER1	//Timer1 overflow interrupt
#endif
void RF_timer_isr(void){
	Cycles++;
}

/*
 * Enciende la recepcion RF y configura el Timer para que incremente
 * cada 1us en la mayoría de frecuencias (4, 8, 16, 32 MHz).
 * Para 24MHz y 48MHz, el timer incrementa cada 0.666us usando prescaler de 4 o 8.
 * 
 * Por defecto la librería mide en ticks del timer y son los umbrales los que se pasan
 * a ticks al compilar; GetRFTime() devuelve us. Con RF_RX_US convierte cada pulso a
 * microsegundos reales con la macro RF_TICKS_TO_US() y todo se mide en us. Solo cambia
 * algo a 24 y 48 MHz (ver rf_rx.h).
 */
void EncenderRF(void){
#ifdef RF_RX_TIMER0
	//timer0 config
	#if getenv("CLOCK") == 4000000
		setup_timer_0(T0_INTERNAL|T0_DIV_1);
	#elif getenv("CLOCK") == 8000000
		setup_timer_0(T0_INTERNAL|T0_DIV_2);
	#elif getenv("CLOCK") == 16000000
		setup_timer_0(T0_INTERNAL|T0_DIV_4);
	#elif getenv("CLOCK") == 32000000
		setup_timer_0(T0_INTERNAL|T0_DIV_8);
	#elif getenv("CLOCK") == 24000000
		// 24MHz: Finstr=6MHz, DIV_4 -> 1.5MHz (0.666uS por tick)
		setup_timer_0(T0_INTERNAL|T0_DIV_4);
	#elif getenv("CLOCK") == 48000000
		// 48MHz: Finstr=12MHz, DIV_8 -> 1.5MHz (0.666uS por tick)
		setup_timer_0(T0_INTERNAL|T0_DIV_8);
	#else
		#ERROR "La velocidad del PIC debe ser de 4, 8, 16, 24, 32 o 48Mhz"
	#endif

	enable_interrupts(INT_TIMER0);	//enable interrupt
#else
	//timer1 config
	#if getenv("CLOCK") == 4000000
		setup_timer_1(T1_INTERNAL|T1_DIV_BY_1);
	#elif getenv("CLOCK") == 8000000
		setup_timer_1(T1_INTERNAL|T1_DIV_BY_2);
	#elif getenv("CLOCK") == 16000000
		setup_timer_1(T1_INTERNAL|T1_DIV_BY_4);
	#elif getenv("CLOCK") == 32000000
		setup_timer_1(T1_INTERNAL|T1_DIV_BY_8);
	#elif getenv("CLOCK") == 24000000
		// 24MHz: Finstr=6MHz, DIV_BY_4 -> 1.5MHz (0.666uS por tick)
		setup_timer_1(T1_INTERNAL|T1_DIV_BY_4);
	#elif getenv("CLOCK") == 48000000
		// 48MHz: Finstr=12MHz, DIV_BY_8 -> 1.5MHz (0.666uS por tick)
		setup_timer_1(T1_INTERNAL|T1_DIV_BY_8);
	#else
		#ERROR "La velocidad del PIC debe ser de 4, 8, 16, 24, 32 o 48Mhz"
	#endif

	enable_interrupts(INT_TIMER1);	//enable interrupt
#endif

	RF_Resync();					//estado limpio y flanco de subida
	enable_interrupts(INT_EXT);		//habilitamos interrupcion por flanco
	enable_interrupts(GLOBAL);		//habilitamos interrupciones globales
}

/*
 * Apaga la recepcion RF y modulos asociados
 */
void ApagarRF(void){
#ifdef RF_RX_TIMER0
	disable_interrupts(INT_TIMER0);
#else
	disable_interrupts(INT_TIMER1);
#endif
	
	disable_interrupts(INT_EXT);
}

#if defined(RF_DECODE_V0)
/* ORIGINAL v0 */
/*
 * Va incluyendo cada bit que se va recibiento en rfBuffer y comprueba si se han
 * recibido todos los bits incluido el sync del final. Cuando se recibieron
 * todos los bits esperados y el sync, la funcion devuelve TRUE
 * 
 * Ocupa unos 230 de ROM
 */
#define MIN_ZERO	15		//duty en %: cero teorico = 25
#define MAX_ZERO	35
#define MIN_ONE		65		//uno teorico = 75
#define MAX_ONE		85
#define MIN_SYNC	1		//sync teorico = 3,125
#define MAX_SYNC	5
short DataFrameComplete(void){
int8 Duty;
	//comprobamos si el pulso es suficientemente largo y asi evitar analizar "ruido"
	if(TotalPulseDuration > RF_MIN_PULSE_UNITS){
		Duty = ((int32)HighPulseDuration * 100) / TotalPulseDuration;
		
		/* PULSO SYNC */
		if((MIN_SYNC <= Duty) && (Duty <= MAX_SYNC)){
			if(CountedBits == RF_BUFFER_SIZE){		//la trama esta completa?
				CountedBits = 0;				//reinicio variable
				rfBuffer.Bytes.Nul = 0;
				rfReceived.Completo = rfBuffer.Completo;
				RestartRFmantenido();
				LastFrameDuration = TotalFrameDuration;
				TotalFrameDuration = 0;
				return(TRUE);					//trama completa, devuelvo TRUE
			}

			CountedBits = 0;					//reinicio variable
		}
		/* PULSO CERO */
		else if((MIN_ZERO <= Duty) && (Duty <= MAX_ZERO)){
			shift_right(&rfBuffer,3,0);			//"empujo" el bit recibido por la derecha
			
			if(CountedBits < RF_BUFFER_SIZE)		//no puede ser mayor que BUFFER_SIZE
				++CountedBits;					//suma uno
		}
		/* PULSO UNO */
		else if((MIN_ONE <= Duty) && (Duty <= MAX_ONE)){
			shift_right(&rfBuffer,3,1);			//"empujo" el bit recibido por la derecha
			
			if(CountedBits < RF_BUFFER_SIZE)		//no puede ser mayor que BUFFER_SIZE
				++CountedBits;					//suma uno
		}
		/* RUIDO */
		else{
			CountedBits = 0;	//reinicio variable
			TotalFrameDuration = 0;
		}
	}
	//esto es ruido, el pulso es menor a lo que podemos esperar
	else{
		CountedBits = 0;		//reinicio variable
		TotalFrameDuration = 0;
	}
	
	return(FALSE);				//trama incompleta, devuelvo FALSE
}
#elif defined(RF_DECODE_V1)
/* OPTIMIZADA v1 */
/*
 * Igual que original en funcionamiento, pero es mas rapida y menos restrictiva
 * a la hora de diferenciar los bits. Basicamente por encima del 50% del duty
 * es un 1, y por debajo es un 0.
 * Al ser menos restrictiva en teoria es mas facil que un ruido al azar pueda
 * activarla. Pero en la practica, necesita completar 24 bits y un sync todos
 * con una duracion minima que si fuese ruido seria dificil de saltarse. Ademas
 * si fuese el caso, luego se tiene que comparar con una direccion previamente
 * guardada, lo que hace practicamente imposible que un ruido al azar pueda 
 * activar nuestro dispositivo.
 * 
 * Utiliza el SYNC como final de la trama de pulsos. En los mandos learning code
 * el SYNC se envia al principio, lo que hace que se pierda la primer trama de datos
 * 
 * Ocupa unos 143 de ROM
 */
short DataFrameComplete(void){
int16 syncMin = TotalPulseDuration >> 6;	//duty tiene que ser mayor que el tiempo total / 64
int16 syncMax = TotalPulseDuration >> 4;	//duty tiene que ser menor que el tiempo total / 16
int16 dutyLowMax = TotalPulseDuration >> 1;	//duty tiene que ser menor que el tiempo total / 2
		
	if(TotalPulseDuration > RF_MIN_PULSE_UNITS){		//check if pulse is long enough, to avoid noise
		
		/* PULSO SYNC */
		if((HighPulseDuration > syncMin) && (HighPulseDuration < syncMax)){
			if(CountedBits == RF_BUFFER_SIZE){	//data frame complete?
				CountedBits = 0;			//restart counted bits
				rfBuffer.Bytes.Nul = 0;
				rfReceived.Completo = rfBuffer.Completo;
				RestartRFmantenido();
				
				LastFrameDuration = TotalFrameDuration;
				TotalFrameDuration = 0;
				return(TRUE);				//data frame complete, returns TRUE
			}

			CountedBits = 0;				//restart counted bits
		}
		else{
			/* PULSO CERO */
			if(HighPulseDuration < dutyLowMax){
				shift_right(&rfBuffer,3,0);	//shift in received bit
			}
			/* PULSO UNO */
			else{
				shift_right(&rfBuffer,3,1);	//shift in received bit
			}
			
			if(CountedBits < RF_BUFFER_SIZE)	//no more than RF_BUFFER_SIZE
				++CountedBits;				//adds one
		}
	}
	else{
		CountedBits = 0;	//noise
		TotalFrameDuration = 0;
	}
	
	return(FALSE);			//incomplete data frame, returns FALSE
}
#elif defined(RF_DECODE_V3)
/* SYNC AL FINAL CON BIT CENTINELA V3 */
/*
 * Cada pulso entra como bit en rfShift (4 bytes) sin contar bits. Al llegar un
 * SYNC se mira si desde el SYNC anterior han entrado exactamente 24 bits: el SYNC
 * deja un 1 (centinela) en el bit 31 y cada bit lo desplaza una posicion a la
 * derecha, asi que tras 24 bits el centinela queda en el bit 7 y el byte bajo vale
 * 0x80. Con menos o mas bits el byte bajo es otro valor y la trama se descarta.
 * Valida la trama con el SYNC de antes y el de despues (formato PT2262: palabra +
 * SYNC), por lo que la trama se entrega un SYNC mas tarde que en V2 (~32 alfa).
 */
rfRemote rfShift;

short DataFrameComplete(void){
int16 syncMin = TotalPulseDuration >> 6;
int16 syncMax = TotalPulseDuration >> 4;
int16 dutyLowMax = TotalPulseDuration >> 1;

	if(TotalPulseDuration < RF_MIN_PULSE_UNITS){		//ruido: invalida lo recibido
		rfShift.Bytes.Lo = 0;
		TotalFrameDuration = 0;
		return(FALSE);
	}

	/* PULSO SYNC */
	if((HighPulseDuration > syncMin) && (HighPulseDuration < syncMax)){
		if(rfShift.Bytes.Lo == 0x80){		//exactamente 24 bits desde el SYNC anterior
			rfReceived.Completo = rfShift.Completo >> 8;
			rfShift.Completo = 0x80000000;	//centinela para la siguiente trama
			RestartRFmantenido();
			LastFrameDuration = TotalFrameDuration;
			TotalFrameDuration = 0;
			return(TRUE);
		}
		rfShift.Completo = 0x80000000;		//centinela
		TotalFrameDuration = 0;
		return(FALSE);
	}

	/* PULSO CERO / UNO */
	shift_right(&rfShift, 4, HighPulseDuration >= dutyLowMax);
	return(FALSE);
}
#elif defined(RF_DECODE_V4)
/* SYNC AL PRINCIPIO CON BIT CENTINELA V4 */
/*
 * Como V2 (el SYNC marca el inicio y la trama se entrega en el bit 24), pero sin
 * contador de bits: el SYNC deja un 1 (centinela) en el bit 31 de rfShift y cada
 * bit lo desplaza a la derecha. Cuando el centinela llega al bit 7 (byte bajo =
 * 0x80) han entrado 24 bits y la trama esta completa.
 */
rfRemote rfShift;

short DataFrameComplete(void){
int16 syncMin = TotalPulseDuration >> 6;
int16 syncMax = TotalPulseDuration >> 4;
int16 dutyLowMax = TotalPulseDuration >> 1;

	if(TotalPulseDuration < RF_MIN_PULSE_UNITS){		//ruido: invalida lo recibido
		rfShift.Completo = 0;
		TotalFrameDuration = 0;
		return(FALSE);
	}

	/* PULSO SYNC */
	if((HighPulseDuration > syncMin) && (HighPulseDuration < syncMax)){
		rfShift.Completo = 0x80000000;		//centinela
		return(FALSE);
	}

	if(rfShift.Completo == 0){				//sin SYNC previo: ruido
		TotalFrameDuration = 0;
		return(FALSE);
	}

	/* PULSO CERO / UNO */
	shift_right(&rfShift, 4, HighPulseDuration >= dutyLowMax);

	if(rfShift.Bytes.Lo == 0x80){			//24 bits desde el SYNC
		rfReceived.Completo = rfShift.Completo >> 8;
		rfShift.Completo = 0;
		RestartRFmantenido();
		LastFrameDuration = TotalFrameDuration;
		TotalFrameDuration = 0;
		return(TRUE);
	}
	return(FALSE);
}
#else
/* OPTIMIZADA CON SYNC AL PRINCIPIO V2 */
/* 
 * Parecida a v1, pero utiliza el SYNC como inicio de la trama
 * 
 * Ocupa 161 de ROM
 */
short DataFrameComplete(void){
int16 syncMin = TotalPulseDuration >> 6;	//duty tiene que ser mayor que el tiempo total / 64 (>1.56%))
int16 syncMax = TotalPulseDuration >> 4;	//duty tiene que ser menor que el tiempo total / 16 (<6.25%)
int16 dutyLowMax = TotalPulseDuration >> 1;	//duty tiene que ser menor que el tiempo total / 2 (>50%)
	
	if(TotalPulseDuration < RF_MIN_PULSE_UNITS){		//check if pulse is long enough, to avoid noise
		//noise
		LimpiarRF();
		return(FALSE);
	}
		
	/* PULSO SYNC */
	if((HighPulseDuration > syncMin) && (HighPulseDuration < syncMax)){
		CountedBits = 0;				//restart counted bits
		flagPulseSync = TRUE;
	}
	else if(flagPulseSync == TRUE){
	/* PULSO CERO */
		if(HighPulseDuration < dutyLowMax){
			shift_right(&rfBuffer,3,0);	//shift in received bit 0
		}
	/* PULSO UNO */
		else{
			shift_right(&rfBuffer,3,1);	//shift in received bit 1
		}

		++CountedBits;				//adds one

		//else{							//assume frame is complete
		if(CountedBits == RF_BUFFER_SIZE){	//data frame complete?
			//CountedBits = 0;			//restart counted bits (not needed? as its already cleared on sync pulse)
			flagPulseSync = FALSE;

			rfBuffer.Bytes.Nul = 0;		//clear the null byte, as it may have spureus data and will not match with the expected value
			rfReceived.Completo = rfBuffer.completo;	//copy the value in buffer to rfReceived
			RestartRFmantenido();

#warning "Sometimes spureus rf make a 0xFFFFFF value?"
//esto genera problema con mandos almacenados. Las posiciones vacias tambien son 0xFFFFFF.
//Habria que filtrar las activaciones desde la libreria o que el programa sea el que no tenga en cuenta eso?
		
			/*LED = false;
			delay_us(1);
			LED = true;*/

			LastFrameDuration = TotalFrameDuration;
			TotalFrameDuration = 0;

			return(TRUE);				//data frame complete, returns TRUE
		}
	}
	else{
		CountedBits = 0;	//noise
		TotalFrameDuration = 0;
	}
	
	return(FALSE);			//incomplete data frame, returns FALSE
}
#endif

/*
 * Calcula el tiempo transcurrido entre un flanco y el siguiente
 * En el flanco descendente (↓) cuenta el la parte alta del pulso
 * En el flanco ascendente (↑) cuenta la duracion total del pulso
 * Se entiende un pulso completo en el flanco ascendente
 * Devuelve TRUE si hay un pulso completo
 * 
 * Hay que hacer calculos de tiempo con la duracion de los pulsos
 * HighPulseDuration = duracion de la parte alta del pulso
 * TotalPulseDuration = duracion del pulso completo (H+L)
 * TotalFrameDuratio = duracion de todos los pulsos que componen una trama
 * TimeSinceLastValidFrame = tiempo transcurrido desde la ultima trama recibida
 * 
 * Ocupa 155 de ROM (usando timer 0)
 * Ocupa 158 de ROM (usando timer 1)
 */
short CalcTimes(void){
int1 PulseReady = FALSE;
int1 hayFlanco = FALSE;
int1 subida = FALSE;
int32 ticks = 0;	//variable temporal para almacenar ticks
int32 time = 0;		//variable temporal para almacenar tiempos

#ifdef RF_RX_FIFO
	if(RfFifoOvf == TRUE){			//se perdieron flancos: se vacia la cola y se empieza de nuevo
		RF_Resync();
	}
	else if(RfFifoN > 0){
		ticks = RfFifoT[RfFifoOut];
		subida = (RfFifoE[RfFifoOut] == RISING);
		RfFifoOut = (RfFifoOut + 1) & (RF_FIFO_SIZE - 1);
		RfFifoN--;					//DECF: atomico frente a la ISR
		hayFlanco = TRUE;
	}
#else
	if(flagPulse == TRUE){
		flagPulse = FALSE;
		
		//asumimos que un pulso no puede durar mas de 65535 uS
#ifdef RF_RX_TIMER0
		ticks = make32((int8)(CountedCycles >> 8), (int8)CountedCycles, TmrVal);	//vueltas*256 + timer, en 32 bits y sin multiplicar (E5)
#else
		ticks = TmrVal;										//obtenemos duracion del ultimo pulso
#endif
		subida = (INTEDG == FALLING);	//ya se invirtio: el que llego fue de subida
		hayFlanco = TRUE;
	}
#endif

	//si hubo pulso cuenta duracion del pulso, duracion de la trama y tiempo desde ultima trama
	if(hayFlanco == TRUE){
		time = RF_TICKS_TO_UNITS(ticks);	//convertimos a uS solo con RF_RX_US
		
		//hubo flanco ascendente __↑̅̅|__
		if(subida == TRUE){
			TotalPulseDuration = time;												//guardamos tiempo desde el ultimo pulso
			TotalFrameDuration = TotalFrameDuration + TotalPulseDuration;			//incrementamos duracion de la trama
			TimeSinceLastValidFrame = TimeSinceLastValidFrame + TotalPulseDuration;	//incrementamos tiempo desde ultima trama
			
			time = TimeSinceLastValidFrame;
			PulseReady = TRUE;
		}
		//hubo flanco descendente __|̅̅↓__
		else{
			HighPulseDuration = time;
		}
	}
	//si no hubo pulso cuenta el tiempo desde la ultima trama para RFmantenido
	//Cycles y no CountedCycles, que se congela en el ultimo flanco: en silencio hay
	//que seguir contando las vueltas del timer desde el ultimo flanco ascendente
	else{
		ticks = ((int32)Cycles * TIMER_MAX_VAL) + GET_TIMER_VAL;
		time = TimeSinceLastValidFrame + RF_TICKS_TO_UNITS(ticks);
	}
	
	//si el tiempo es mayor al establecido para RFmantenido, entonces lo apaga
	if(time > RF_MANTENIDO_TIME_OUT_UNITS){
		RestartRFmantenido();
		RFmantenido = FALSE;
	}
	
	return(PulseReady);
}

/*
 * Llamar a esta funcion en el loop principal para que se detecten
 * los bits de RF. Devuelve TRUE cuando la trama esta completa
 * 
 * Usa 9 de ROM
 */
short DataReady(void){
#ifdef RF_RX_FIFO
	//procesa todos los flancos pendientes de la cola (o hasta completar una trama)
	do{
		if(CalcTimes() == TRUE){			//comprueba si se recibio pulso
			if(DataFrameComplete() == TRUE)
				return(TRUE);
		}
	}while(RfFifoN > 0);
	
	return(FALSE);
#else
	if(CalcTimes() == TRUE){				//comprueba si se recibio pulso
		return(DataFrameComplete());
	}
	
	return(FALSE);	//default behaviour
#endif
}

/*
 * Devuelve el tiempo que ha durado la ultima trama RF
 * Devuelve el valor en microsegundos (us) en los dos modos. Por defecto
 * convierte al leer con RfTicksDiv3(), que solo ocupa ROM si se llama a esta
 * funcion; con RF_RX_US ya esta en us
 *
 * Usa 10 de ROM
 */
int32 GetRFTime(void){
	return(RF_UNITS_TO_US(LastFrameDuration));
}

/*
 * Llamar a esta funcion cuando queremos que RFmantenido no llegue al tiempo
 * Por ejemplo, cuando llega una nueva trama de datos, o si estamos haciendo
 * algo que bloquea el RF
 * 
 * Usa 5 de ROM
 */
void RestartRFmantenido(void){
	TimeSinceLastValidFrame = 0;
}

/*
 * Limpia los pulsos recibidos y reinicia las variables
 */
void LimpiarRF(void){
	CountedBits = 0;	//noise
	TotalFrameDuration = 0;
	flagPulseSync = FALSE;
#if defined(RF_DECODE_V3) || defined(RF_DECODE_V4)
	rfShift.Completo = 0;
#endif
}

/*
 * Vuelve a sincronizar la recepcion despues de un rato con las interrupciones
 * desactivadas (grabar en EEPROM, enviar a WS2812...). Si en ese rato llegaron
 * dos flancos, INTEDG queda al reves que la senal y se miden las partes altas
 * como bajas hasta que el ruido lo corrige. Descarta la trama a medias, vacia la
 * cola de flancos y espera al siguiente flanco de subida.
 * EncenderRF() y las funciones que graban en EEPROM ya la llaman.
 * No enciende la recepcion si estaba apagada con ApagarRF().
 */
void RF_Resync(void){
int1 activa = interrupt_enabled(INT_EXT);
	disable_interrupts(INT_EXT);
	LimpiarRF();
	flagPulse = FALSE;
#ifdef RF_RX_FIFO
	RfFifoIn = 0;
	RfFifoOut = 0;
	RfFifoN = 0;
	RfFifoOvf = FALSE;
#endif
	ext_int_edge(L_TO_H);
	clear_interrupt(INT_EXT);
	if(activa)
		enable_interrupts(INT_EXT);
}