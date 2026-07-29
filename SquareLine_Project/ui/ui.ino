#include <lvgl.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <Adafruit_ADS7830.h>
#include <ui.h>

/*Don't forget to set Sketchbook location in File/Preferences to the path of your UI project (the parent foder of this INO file)*/

/*Change to your screen resolution*/
static const uint16_t screenWidth  = 320;
static const uint16_t screenHeight = 240;

static lv_disp_draw_buf_t draw_buf;
static lv_color_t buf[ screenWidth * screenHeight / 10 ];

TFT_eSPI tft = TFT_eSPI(screenWidth, screenHeight); /* TFT instance */

Adafruit_ADS7830 adc1 = Adafruit_ADS7830();
Adafruit_ADS7830 adc2 = Adafruit_ADS7830();
Adafruit_ADS7830 adc3 = Adafruit_ADS7830();
Adafruit_ADS7830 adc4 = Adafruit_ADS7830();

extern lv_obj_t * ui_NoseThroat;
extern lv_obj_t * ui_Trachea;
extern lv_obj_t * ui_TubePosition;
extern lv_obj_t * ui_Timing;
extern lv_obj_t * ui_Cough;

uint8_t M1[16];
uint8_t M2[16];
uint8_t N[2];
uint8_t P[2];
uint8_t U[8];
uint8_t D[8];

uint8_t trachea[8];

static const uint32_t countdownDurationMs = 15000;
static bool countdownRunning = false;
static bool previousNoseDetected = false;
static bool previousThroatDetected = false;
static bool latchedThroatDetected = false;
static bool esophagusLoopActive = false;
static uint32_t esophagusLoopStartMs = 0;
static uint32_t countdownStartMs = 0;
static bool attemptResultActive = false;
static uint32_t attemptResultStartMs = 0;
static bool esophagusResultActive = false;
static uint32_t esophagusResultStartMs = 0;
static lv_color_t timingNormalColor;
static bool timingNormalColorCaptured = false;

int tube_position(const uint8_t array[], int size)
{
    for (int i = size - 1; i >= 0; i--)
    {
        if (array[i] == 1)
        {
            return i + 1;
        }
    }
    return 0;
}


#if LV_USE_LOG != 0
/* Serial debugging */
void my_print(const char * buf)
{
    Serial.printf(buf);
    Serial.flush();
}
#endif

/* Display flushing */
void my_disp_flush( lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p )
{
    uint32_t w = ( area->x2 - area->x1 + 1 );
    uint32_t h = ( area->y2 - area->y1 + 1 );

    tft.startWrite();
    tft.setAddrWindow( area->x1, area->y1, w, h );
    tft.pushColors( ( uint16_t * )&color_p->full, w * h, true );
    tft.endWrite();

    lv_disp_flush_ready( disp );
}

/*Read the touchpad*/
void my_touchpad_read( lv_indev_drv_t * indev_driver, lv_indev_data_t * data )
{
    uint16_t touchX = 0, touchY = 0;

    bool touched = tft.getTouch( &touchX, &touchY, 600 );

    if( !touched )
    {
        data->state = LV_INDEV_STATE_REL;
    }
    else
    {
        data->state = LV_INDEV_STATE_PR;

        /*Set the coordinates*/
        data->point.x = touchY;
        data->point.y = 240 - touchX;

        Serial.print( "Data x " );
        Serial.println( touchX );

        Serial.print( "Data y " );
        Serial.println( touchY );
    }
}

void setup()
{
    Serial.begin( 115200 ); /* prepare for possible serial debug */

    if (!adc1.begin(0x48)) {
        Serial.println("Failed to find ADS7830 at 0x48");
    }
    if (!adc2.begin(0x49)) {
        Serial.println("Failed to find ADS7830 at 0x49");
    }
    if (!adc3.begin(0x4A)) {
        Serial.println("Failed to find ADS7830 at 0x4A");
    }
    if (!adc4.begin(0x4B)) {
        Serial.println("Failed to find ADS7830 at 0x4B");
    }

    uint16_t calData[5] = { 335, 3374, 487, 3393, 2 };
    tft.setTouch(calData);
    String LVGL_Arduino = "Hello Arduino! ";
    LVGL_Arduino += String('V') + lv_version_major() + "." + lv_version_minor() + "." + lv_version_patch();
    
    Serial.println( LVGL_Arduino );
    Serial.println( "I am LVGL_Arduino" );

    lv_init();

#if LV_USE_LOG != 0
    lv_log_register_print_cb( my_print ); /* register print function for debugging */
#endif
    lv_disp_draw_buf_init( &draw_buf, buf, NULL, screenWidth * screenHeight / 10 );

    tft.begin();          /* TFT init */
    tft.setRotation( 3 ); /* Landscape orientation, flipped */

    /*Initialize the display*/
    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init( &disp_drv );
    /*Change the following line to your display resolution*/
    disp_drv.hor_res = screenWidth;
    disp_drv.ver_res = screenHeight;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register( &disp_drv );

    /*Initialize the (dummy) input device driver*/
    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init( &indev_drv );
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = my_touchpad_read;
    lv_indev_drv_register( &indev_drv );


    ui_init();

    randomSeed(micros());

    timingNormalColor = lv_obj_get_style_text_color(ui_Timing, LV_PART_MAIN);
    timingNormalColorCaptured = true;
    
    Serial.println( "Setup done" );
}

void loop()
{
    lv_timer_handler(); /* let the GUI do its work */
    lv_tick_inc(5);

    static unsigned long lastAdcUpdate = 0;
    if (millis() - lastAdcUpdate >= 100)
    {
        lastAdcUpdate = millis();

        char labelText[64];

        uint8_t m2Index = 0;
        for (uint8_t ch = 0; ch < 8; ch++)
        {
            M1[m2Index++] = adc1.readADCsingle(ch);
        }
        for (uint8_t ch = 0; ch < 8; ch++)
        {
            M1[m2Index++] = adc2.readADCsingle(ch);
        }

        uint8_t m1Index = 0;
        for (uint8_t ch = 0; ch < 8; ch++)
        {
            M2[m1Index++] = adc3.readADCsingle(ch);
        }
        for (uint8_t ch = 0; ch < 8; ch++)
        {
            M2[m1Index++] = adc4.readADCsingle(ch);
        }

        for (uint8_t i = 0; i < 16; i++)
        {
            M1[i] = (M1[i] < 220) ? 1 : 0;
            M2[i] = (M2[i] < 220) ? 1 : 0;
        }

        // Comment False Positive Sensors to remove its effects
        D[0] = M2[2];
        //D[2] = M2[3];
        //D[4] = M2[4];
        D[6] = M2[5];
        U[1] = M2[8];
        //U[3] = M2[9];
        U[5] = M2[10];
        U[7] = M2[11];

        //N[1] = M1[0];
        N[0] = M1[1];
        U[0] = M1[2];
        U[2] = M1[3];
        U[4] = M1[4];
        U[6] = M1[5];
        P[0] = M1[6];
        P[1] = M1[7];
        //D[1] = M1[8];
        D[3] = M1[9];
        D[5] = M1[10];
        D[7] = M1[11];

        bool noseDetected = N[0] || N[1];
        bool throatDetected = P[0] || P[1];

        if (countdownRunning && throatDetected)
        {
            latchedThroatDetected = true;
        }

        bool displayedThroatDetected = throatDetected || (countdownRunning && latchedThroatDetected);

        for (uint8_t i = 0; i < 8; i++)
        {
            trachea[i] = (U[i] || D[i]) ? 1 : 0;
        }

        int tubePos = tube_position(trachea, 8);
        
        if (tubePos < 0)
        {
            tubePos = 0;
        }
        if (tubePos > 8)
        {
            tubePos = 8;
        }

        int pos = snprintf(labelText, sizeof(labelText), "Trachea: ");
        for (int i = 0; i < 8 && pos > -1 && pos < (int)sizeof(labelText); i++)
        {
            if (i < tubePos)
            {
                pos += snprintf(labelText + pos, sizeof(labelText) - pos, "|||");
                if (i + 1 < tubePos)
                {
                    pos += snprintf(labelText + pos, sizeof(labelText) - pos, " ");
                }
            }
            else
            {
                pos += snprintf(labelText + pos, sizeof(labelText) - pos, "□");
            }
        }

        lv_label_set_text(ui_Trachea, labelText);

        snprintf(labelText, sizeof(labelText), "Nose: %s        Throat: %s",
             noseDetected ? "Yes" : "No",
               displayedThroatDetected ? "Yes" : "No");
        lv_label_set_text(ui_NoseThroat, labelText);
        
        snprintf(labelText, sizeof(labelText), "Tube Position: %d", tubePos);
        lv_label_set_text(ui_TubePosition, labelText);       

        if (displayedThroatDetected && !previousThroatDetected)
        {
            if (random(100) < 80)
            {
                esophagusLoopActive = true;
                esophagusLoopStartMs = millis();
                attemptResultActive = false;
                lv_obj_add_flag(ui_Cough, LV_OBJ_FLAG_HIDDEN);
            }
            else
            {
                lv_obj_add_flag(ui_Cough, LV_OBJ_FLAG_HIDDEN);
            }
        }
        else if (!displayedThroatDetected && previousThroatDetected)
        {
            lv_obj_add_flag(ui_Cough, LV_OBJ_FLAG_HIDDEN);
        }

        if (esophagusLoopActive && (millis() - esophagusLoopStartMs >= 3000U))
        {
            uint32_t elapsedMs = millis() - countdownStartMs;
            int32_t remainingMs = (int32_t)countdownDurationMs - (int32_t)elapsedMs;
            bool goodAttempt = (!noseDetected && remainingMs > 0);

            esophagusLoopActive = false;
            countdownRunning = false;
            esophagusResultActive = true;
            esophagusResultStartMs = millis();

            if (goodAttempt)
            {
                lv_label_set_text(ui_Cough, "Good Attempt!");
                lv_obj_set_style_text_color(ui_Cough, lv_color_hex(0x00C000), LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            else
            {
                lv_label_set_text(ui_Cough, "Tube in Esophagus: Failed Attempt");
                lv_obj_set_style_text_color(ui_Cough, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
            }

            lv_obj_clear_flag(ui_Cough, LV_OBJ_FLAG_HIDDEN);
        }

        if (countdownRunning && !noseDetected && previousNoseDetected && !esophagusLoopActive)
        {
            uint32_t elapsedMs = millis() - countdownStartMs;
            int32_t remainingMs = (int32_t)countdownDurationMs - (int32_t)elapsedMs;

            countdownRunning = false;
            attemptResultActive = true;
            attemptResultStartMs = millis();

            if (remainingMs > 0)
            {
                lv_label_set_text(ui_Cough, "Good Attempt!");
                lv_obj_set_style_text_color(ui_Cough, lv_color_hex(0x00C000), LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_clear_flag(ui_Cough, LV_OBJ_FLAG_HIDDEN);
            }
            else
            {
                lv_label_set_text(ui_Cough, "Bad Attempt");
                lv_obj_set_style_text_color(ui_Cough, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_clear_flag(ui_Cough, LV_OBJ_FLAG_HIDDEN);
            }
        }

        if (attemptResultActive)
        {
            if (millis() - attemptResultStartMs >= 3000U)
            {
                attemptResultActive = false;
                lv_label_set_text(ui_Cough, "Coughing!");
                lv_obj_set_style_text_color(ui_Cough, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_add_flag(ui_Cough, LV_OBJ_FLAG_HIDDEN);
            }
        }

        if (esophagusResultActive)
        {
            if (millis() - esophagusResultStartMs >= 3000U)
            {
                esophagusResultActive = false;
                lv_label_set_text(ui_Cough, "Coughing!");
                lv_obj_set_style_text_color(ui_Cough, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_add_flag(ui_Cough, LV_OBJ_FLAG_HIDDEN);
            }
        }

        if (noseDetected && !previousNoseDetected)
        {
            countdownStartMs = millis();
            countdownRunning = true;
            latchedThroatDetected = false;
            esophagusLoopActive = false;
            if (timingNormalColorCaptured)
            {
                lv_obj_set_style_text_color(ui_Timing, timingNormalColor, LV_PART_MAIN | LV_STATE_DEFAULT);
            }
        }
        else if (!noseDetected && previousNoseDetected)
        {
            countdownRunning = false;
            latchedThroatDetected = false;
            esophagusLoopActive = false;
        }

        if (countdownRunning)
        {
            uint32_t elapsedMs = millis() - countdownStartMs;
            int32_t remainingMs = (int32_t)countdownDurationMs - (int32_t)elapsedMs;
            int32_t displayMs = remainingMs;

            if (remainingMs <= 5000)
            {
                lv_obj_set_style_text_color(ui_Timing, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            else if (timingNormalColorCaptured)
            {
                lv_obj_set_style_text_color(ui_Timing, timingNormalColor, LV_PART_MAIN | LV_STATE_DEFAULT);
            }

            bool isNegative = false;
            if (displayMs < 0)
            {
                isNegative = true;
                displayMs = -displayMs;
            }

            uint32_t minutes = (uint32_t)displayMs / 60000U;
            uint32_t seconds = ((uint32_t)displayMs % 60000U) / 1000U;
            uint32_t centiseconds = (((uint32_t)displayMs % 1000U) / 10U);

            if (isNegative)
            {
                snprintf(labelText, sizeof(labelText), "-%lu:%02lu.%02lus",
                         (unsigned long)minutes,
                         (unsigned long)seconds,
                         (unsigned long)centiseconds);
            }
            else
            {
                snprintf(labelText, sizeof(labelText), "%lu:%02lu.%02lus",
                         (unsigned long)minutes,
                         (unsigned long)seconds,
                         (unsigned long)centiseconds);
            }

            lv_label_set_text(ui_Timing, labelText);
        }

        previousNoseDetected = noseDetected;
        previousThroatDetected = displayedThroatDetected;
        
        

        lv_timer_handler();
    }

    delay(5);
}
