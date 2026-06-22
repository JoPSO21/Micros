/*
 * Projeto SEL0433 - Entrega Final (Checkpoint 3)
 * Aluno: João Pedro Soares de Oliveira - NUSP: 11493492
 *
 * Funcionalidade:
 * - Contagem regressiva (60s ou 10s) via Timers/Interrupções (Cristal 8MHz)
 * - LCD configurado no PORTD (Padrão customizado do aluno)
 * - Leitura do ADC no pino RA0 (Potenciômetro emulando LM35)
 * - Vref+ externa de 1V no pino RA3
 * - Controle de LED no pino RD7 (Resistência do Forno)
 */

// Definições de pinos do LCD AJUSTADAS PARA O SEU CIRCUITO (PORTD)
sbit LCD_RS at RD0_bit;
sbit LCD_EN at RD1_bit;
sbit LCD_D4 at RD2_bit;
sbit LCD_D5 at RD3_bit;
sbit LCD_D6 at RD4_bit;
sbit LCD_D7 at RD5_bit;

sbit LCD_RS_Direction at TRISD0_bit;
sbit LCD_EN_Direction at TRISD1_bit;
sbit LCD_D4_Direction at TRISD2_bit;
sbit LCD_D5_Direction at TRISD3_bit;
sbit LCD_D6_Direction at TRISD4_bit;
sbit LCD_D7_Direction at TRISD5_bit;

// Pino do LED conectado no RD7 livre
sbit LED_RESISTENCIA at LATD7_bit;

// Variáveis globais voláteis
volatile char tempo_restante = 0;
volatile char modo_ativo = 0; // 0=Parado, 1=60s, 2=10s
volatile char sub_segundo = 0;
volatile char flag_atualiza = 0;

void interrupt() {
    // Interrupção Botão 1 (60s) -> Pino RB1
    if (INT1IF_bit) {
        INT1IF_bit = 0;
        if(modo_ativo == 0) {
            tempo_restante = 60;
            modo_ativo = 1;
            TMR0H = 0x0B; TMR0L = 0xDC; // Carga para 1s com 8MHz e prescaler 1:32
            TMR0ON_bit = 1;
            flag_atualiza = 1;
        }
    }
    
    // Interrupção Botão 2 (10s) -> Pino RB2
    if (INT2IF_bit) {
        INT2IF_bit = 0;
        if(modo_ativo == 0) {
            tempo_restante = 10;
            sub_segundo = 0;
            modo_ativo = 2;
            TMR1H = 0x0B; TMR1L = 0xDC; // Carga para 250ms com 8MHz e prescaler 1:8
            TMR1ON_bit = 1;
            flag_atualiza = 1;
        }
    }
    
    // Interrupção Timer 0 (Base de 1s)
    if (TMR0IF_bit) {
        TMR0IF_bit = 0;
        TMR0H = 0x0B; TMR0L = 0xDC;
        if (tempo_restante > 0) {
            tempo_restante--;
            flag_atualiza = 1;
            if (tempo_restante == 0) TMR0ON_bit = 0;
        }
    }
    
    // Interrupção Timer 1 (Base de 250ms)
    if (TMR1IF_bit) {
        TMR1IF_bit = 0;
        TMR1H = 0x0B; TMR1L = 0xDC;
        if (tempo_restante > 0) {
            sub_segundo++;
            if (sub_segundo >= 4) { // 4 * 250ms = 1 segundo
                sub_segundo = 0;
                tempo_restante--;
                flag_atualiza = 1;
                if (tempo_restante == 0) TMR1ON_bit = 0;
            }
        }
    }
}

void main() {
    unsigned int leitura_adc;
    unsigned long temp_calc;
    char txt_tempo[4];
    char txt_temp[9];
    char centena, dezena, unidade, decimal;
    
    // Configurações I/O
    TRISB1_bit = 1; // Botão INT1 como entrada
    TRISB2_bit = 1; // Botão INT2 como entrada
    TRISD7_bit = 0; // Configura pino do LED (RD7) como saída
    LED_RESISTENCIA = 0;
    
    // Inicializa o ADC antes de configurar registradores (evita bugs do compilador)
    ADC_Init(); 
    
    // ADCON1: Vref+ na entrada externa AN3 (pino RA3), Vref- no Vss (GND). 
    // Configura AN0 a AN3 como canais analógicos para garantir o mapeamento do SimulIDE
    ADCON1 = 0b00011011; 
    
    // Inicialização do LCD
    Lcd_Init();
    Lcd_Cmd(_LCD_CLEAR);
    Lcd_Cmd(_LCD_CURSOR_OFF);
    Lcd_Out(1, 1, "Forno Industrial");
    Lcd_Out(2, 1, "Aguardando...");
    
    // Configuração das Interrupções Externas (Borda de Subida)
    INTEDG1_bit = 1; INTEDG2_bit = 1;
    INT1IF_bit = 0;  INT2IF_bit = 0;
    INT1IE_bit = 1;  INT2IE_bit = 1;
    
    // Configuração dos Timers
    T0CON = 0x04; TMR0IF_bit = 0; TMR0IE_bit = 1; // Timer0: 16-bit, prescaler 1:32
    T1CON = 0x30; TMR1IF_bit = 0; TMR1IE_bit = 1; // Timer1: 16-bit, prescaler 1:8
    
    // Habilita as chaves globais de interrupção
    PEIE_bit = 1; GIE_bit = 1;
    
    while(1) {
        if (modo_ativo > 0) {
            // Coleta a amostra analógica do potenciômetro (LM35) no canal 0 (RA0)
            leitura_adc = ADC_Get_Sample(0);
            
            // Conversão matemática direta para escala de 0 a 100°C com 1 casa decimal:
            // Vref = 1.0V -> Máximo do ADC (1023) equivale a 100.0°C. 
            // Multiplicamos por 1000 para trabalhar com inteiros e evitar o uso de float
            temp_calc = (leitura_adc * 1000) / 1023;
            
            // Controle de Histerese da Resistência (LED)
            // Menor que 60.0°C (600) liga | Maior que 80.0°C (800) desliga
            if (temp_calc < 600) {
                LED_RESISTENCIA = 1;
            } else if (temp_calc > 800) {
                LED_RESISTENCIA = 0;
            }
            
            // Atualiza a tela a cada alteração sinalizada pelos Timers
            if (flag_atualiza) {
                flag_atualiza = 0;
                
                // Formatação do Tempo Regressivo
                txt_tempo[0] = (tempo_restante / 10) + '0';
                txt_tempo[1] = (tempo_restante % 10) + '0';
                txt_tempo[2] = 's';
                txt_tempo[3] = '\0';
                
                // Quebra o valor inteiro da temperatura de volta em caracteres decimais
                centena = (temp_calc / 1000) % 10;
                dezena  = (temp_calc / 100) % 10;
                unidade = (temp_calc / 10) % 10;
                decimal = temp_calc % 10;
                
                // Tratamento estético para omitir zero à esquerda na centena
                if (centena > 0) {
                    txt_temp[0] = centena + '0';
                    txt_temp[1] = dezena + '0';
                } else {
                    txt_temp[0] = ' '; 
                    txt_temp[1] = dezena + '0';
                }
                
                txt_temp[2] = unidade + '0';
                txt_temp[3] = '.';
                txt_temp[4] = decimal + '0';
                txt_temp[5] = ' ';
                txt_temp[6] = 223; // Código ASCII correspondente ao símbolo de grau (°) no LCD
                txt_temp[7] = 'C';
                txt_temp[8] = '\0';
                
                Lcd_Cmd(_LCD_CLEAR);
                Lcd_Out(1, 1, txt_temp);
                Lcd_Out(1, 13, txt_tempo);
                
                if (modo_ativo == 1) Lcd_Out(2, 1, "Modo: Longo");
                if (modo_ativo == 2) Lcd_Out(2, 1, "Modo: Curto");
                
                // Rotina de finalização do processo
                if (tempo_restante == 0) {
                    LED_RESISTENCIA = 0; // Desliga aquecimento
                    Delay_ms(1500);
                    Lcd_Cmd(_LCD_CLEAR);
                    Lcd_Out(1, 1, "Afericao Fim!");
                    Delay_ms(2000);
                    
                    // Reseta display para a tela padrão de espera
                    Lcd_Cmd(_LCD_CLEAR);
                    Lcd_Out(1, 1, "Forno Industrial");
                    Lcd_Out(2, 1, "Aguardando...");
                    modo_ativo = 0;
                }
            }
        }
    }
}