/**/
#ifndef __USER_CONFIG_H__
#define __USER_CONFIG_H__

#define CI_CHIP_TYPE 1302


#define AUDIO_PLAYER_ENABLE 1 //用于屏蔽播放器任务相关代码      0：屏蔽，1：开启

#if AUDIO_PLAYER_ENABLE
#define USE_PROMPT_DECODER 1          //播放器是否支持prompt解码器
#define USE_MP3_DECODER 1             //为1时加入mp3解码器
#define AUDIO_PLAY_SUPPT_MP3_PROMPT 1 //播放器默认开启mp3播报音

#define AUDIO_PLAY_BLOCK_CONT 4 //播放器底层缓冲区个数

// DE-ASR V15: DAC nach Wiedergabe NICHT komplett abschalten (wie offline_asr_sample).
// Bei 0 wird der DAC nach jedem Stop ganz deaktiviert und beim naechsten Start nur
// teilweise wieder hochgefahren (ibas-Stromquelle + Digital-Gain werden uebersprungen)
// -> moegliche Ursache fuer dauerhafte Stille. 1 laesst den DAC an, schaltet nur HPOUT.
#define IF_JUST_CLOSE_HPOUT_WHILE_NO_PLAY 1

// DE-ASR: Verstaerker (PA6/SPK_SD) NUR waehrend der Wiedergabe einschalten (Wert 1).
// Grund: Der Verstaerker (BE8002D, hardwaremaessig ~8x ueber R3/R4) hat ein festes
// Grundrauschen. Bei 1 (dauer-an) hoert man das als DAUER-Hintergrundrauschen im
// Leerlauf - nicht tragbar. Bei 1 schaltet der Player den PA vor/nach jeder Ausgabe,
// sodass der Leerlauf STumm ist. Sprachstoerung bleibt nur leicht (v. a. bei kurzen
// Toenen wie "I'm here"/"OK" akzeptabel).
#define PLAYER_CONTROL_PA 1
#endif

#define USE_ALC_AUTO_SWITCH_MODULE 1 //使用动态alc模块:1开启，0关闭
#define USE_DENOISE_MODULE 0         //使用降噪模块:1开启，0关闭
#define USE_AEC_MODULE 0             //使用回声消除模块:1开启，0关闭

#if USE_AEC_MODULE
#define PAUSE_VOICE_IN_WITH_PLAYING  0//开启aec时关闭
#define HOST_CODEC_CHA_NUM           2
#endif



#define MSG_COM_USE_UART_EN 1
//#define UART_AUTO_TEST          0     //0:串口0位打印关闭自动化测试  串口1通信    1：串口0通信  串口1打印 打开自动化测试

//#ifdef UART_AUTO_TEST           
// #define UART_PROTOCOL_NUMBER (HAL_UART0_BASE)     // 通信口HAL_UART0_BASE ~ HAL_UART2_BASE
// #define CONFIG_CI_LOG_UART HAL_UART1_BASE         //打印口
// #else 
#define UART_PROTOCOL_NUMBER (HAL_UART0_BASE)     // DE-ASR V9: M5-Steckfassung haengt an UART0 (PB5/PB6)!
#define CONFIG_CI_LOG_UART HAL_UART1_BASE         // Druckausgabe weicht auf UART1 (EXT.GPIO) aus
//#endif

#define UART_PROTOCOL_BAUDRATE (UART_BaudRate115200)//通信口波特率 (DE-ASR: M5CoreBasic Grove UART2)

#define UART_PROTOCOL_VER 2 //串口协议版本号，1：一代协议，2：二代协议，255：平台生成协议(只有发送没有接收)

#define USE_CWSL                            1   //命令词自学习(command word self-learning)

#define USE_EXTERNAL_CRYSTAL_OSC             0      //DE-ASR: Modul hat KEINEN Kristall (V14-Test: ohne RC keine Komm.) -> interner RC

#if (USE_EXTERNAL_CRYSTAL_OSC == 0)
#define UART_BAUDRATE_CALIBRATE         0           //是否使能波特率校准功能
#define BAUDRATE_SYNC_PERIOD            60000       // 波特率同步周期，单位毫秒
#define BAUD_CALIBRATE_MAX_WAIT_TIME    60          // 等待反馈包的超时时间，单位毫秒

// #define UART_CALIBRATE_FIX_BAUDRATE UART_PROTOCOL_BAUDRATE            //通信波特率
// #define UART_CALIBRATE_MAX_ERR_PROPORITION  0.08    //波特率允许的最大偏差
// #define UART_CALIBRATE_ARRAY_SIZE   16              //最大数据缓存
// #define UART_CALIBRATE_IO_BASE      PB              //校准波特率的IO口(RX引脚)
// #define UART_CALIBRATE_IO_PIN       pin_1
// #define UART_CALIBRATE_IO_PAD       PB1
// #define UART_CALIBRATE_IRQ          PB_IRQn
// #define UART_CALIBRATE_TIMER        TIMER2
// #define UART_CALIBRATE_TIMER_BASE   HAL_TIMER2_BASE
#endif

#ifndef USE_NIGHT_LIGHT
#define USE_NIGHT_LIGHT                 0   /* PA3 ist UART1_RX – kein Nachtlicht-PWM darauf */
#endif

// DE-ASR V20: Exit-Weck-Ansage deaktivieren. system_msg_deal.c:428 spielt beim
// Timeout nach dem Wecken (ohne Kommando) per prompt_play_by_cmd_string("<inactivate>")
// eine CHINESISCHE Ansage - das war das "nach einem Moment Chinesisch" nach "I'm here".
// sdk_default_config.h setzt PLAY_EXIT_WAKEUP_EN per #ifndef auf 1; hier auf 0 ->
// exit_wakeup_deal() ruft play_exit_wakeup_done_cb(0) direkt, ohne Ton. Weckwort
// ("I'm here") und Kommando ("OK") bleiben englisch.
#ifndef PLAY_EXIT_WAKEUP_EN
#define PLAY_EXIT_WAKEUP_EN             0
#endif
#endif /* _USER_CONFIG_H_ */
