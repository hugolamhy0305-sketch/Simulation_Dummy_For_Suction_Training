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

uint8_t M1[16];
uint8_t M2[16];
uint8_t N[2];
uint8_t P[2];
uint8_t U[8];
uint8_t D[8];

uint8_t trachea[8];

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

void print_array(char *labelText, size_t labelTextSize, int &len, const char *name, const uint8_t array[], uint8_t size)
{
    len += snprintf(labelText + len, labelTextSize - len, "%s: ", name);
    for (uint8_t i = 0; i < size; i++)
    {
        len += snprintf(labelText + len, labelTextSize - len, "%u%s", array[i], (i < (size - 1)) ? " " : "");
    }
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

        char labelText[512];
        int len = snprintf(labelText, sizeof(labelText), "");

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

        N[1] = M2[1];
        //N[0] = M2[0];
        U[0] = M1[2];
        U[2] = M1[3];
        U[4] = M1[4];
        U[6] = M1[5];
        P[0] = M1[6];
        P[1] = M1[7];
        //D[1] = M1[8];
        //D[3] = M1[9];
        D[5] = M1[10];
        D[7] = M1[11];

        for (uint8_t i = 0; i < 8; i++)
        {
            trachea[i] = (U[i] || D[i]) ? 1 : 0;
        }

        print_array(labelText, sizeof(labelText), len, "M1", M1, 16);
        len += snprintf(labelText + len, sizeof(labelText) - len, "\n");
        print_array(labelText, sizeof(labelText), len, "M2", M2, 16);
        len += snprintf(labelText + len, sizeof(labelText) - len, "\n");
        print_array(labelText, sizeof(labelText), len, "N", N, 2);
        len += snprintf(labelText + len, sizeof(labelText) - len, "\n");
        print_array(labelText, sizeof(labelText), len, "P", P, 2);
        len += snprintf(labelText + len, sizeof(labelText) - len, "\n");
        print_array(labelText, sizeof(labelText), len, "U", U, 8);
        len += snprintf(labelText + len, sizeof(labelText) - len, "\n");
        print_array(labelText, sizeof(labelText), len, "D", D, 8);
        len += snprintf(labelText + len, sizeof(labelText) - len, "\n");
        print_array(labelText, sizeof(labelText), len, "trachea", trachea, 8);

        len += snprintf(labelText + len, sizeof(labelText) - len, "\ntube position: %d", tube_position(trachea, 8));

        Serial.println(labelText);
        ui_Screen1_set_label_text(labelText);
        lv_timer_handler();
    }

    delay(5);
}
