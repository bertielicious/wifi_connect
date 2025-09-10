#include <stdio.h>              //Gives you printf() for printing the temperature
#include "freertos/FreeRTOS.h"  //Brings in FreeRTOS APIs and types like vTaskDelay() and portTICK_PERIOD_MS
#include "freertos/task.h"
#include "driver/i2c.h"         //ESP-IDF I²C master driver: config structs, command link APIs, etc.
#include "esp_types.h"          //ESP-IDF base types (e.g., bool, fixed-width ints)

#define SDA_GPIO 26             //Sets SDA on GPIO 26, SCL on GPIO 25 (change to match your wiring)
#define SCL_GPIO 25
#define LM75A_ADDRESS 0X48  //0x48 is the 7-bit LM75A base address when A2/A1/A0 pins are all low. 
                            //If those pins are wired differently, this value changes (0x48–0x4F)

void app_main()             //Entry point of program
{                           //I²C configuration
    i2c_config_t i2c_config = 
    {
        .mode = I2C_MODE_MASTER,    //Uses the ESP32 as the I²C master
        .sda_io_num = SDA_GPIO,     //Assigns SDA/SCL pins
        .scl_io_num = SCL_GPIO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE, //Enables internal pull-ups
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000}; //Sets bus speed to 100 kHz (standard mode)
    i2c_param_config(I2C_NUM_0, &i2c_config); //Apply the configuration to I²C controller 0

    i2c_driver_install(I2C_NUM_0, I2C_MODE_MASTER, 0, 0, 0); //Install the driver for controller 0 as master. 
                                                            //The three zeros are for RX/TX buffer sizes and flags 
                                                            //(not needed for master in “command link” mode).
while(1)        //Infinite loop: read and print temperature once per second
    {
    uint8_t raw[2]; //Two-byte buffer for the LM75A temperature register (MSB first)
    i2c_cmd_handle_t cmd_handle = i2c_cmd_link_create(); //Create a “command link” (a small list of I²C operations to send as one transaction)
    i2c_master_start(cmd_handle); //Emit an I²C START condition
    i2c_master_write_byte(cmd_handle, (LM75A_ADDRESS << 1) | I2C_MASTER_READ, true); //Send the address byte with the READ bit set
                                                                                    //true = expect the slave to ACK; driver will error if NACKed
    //i2c_master_read(cmd_handle, (uint8_t *)&raw, 2, I2C_MASTER_ACK);    //Queue a read of 2 bytes into raw
    i2c_master_read(cmd_handle, raw, 2, I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd_handle);    //Queue a STOP condition
    i2c_master_cmd_begin(I2C_NUM_0, cmd_handle, 1000 / portTICK_PERIOD_MS); //Send the whole command link to the bus with a 1000 ms timeout
    i2c_cmd_link_delete(cmd_handle); //Free the command link
    
    //Convert raw bytes to °C
   /* bool isNeg = false;
    if (raw[0] & 0x80)
    {
        isNeg = true;
        raw[0] = raw[0] & 0x7f;
    } *///Checks the sign bit (bit 15 of the 16-bit register, i.e., bit 7 of the first byte) and clears it

    //int16_t data = (raw[0] << 8 | raw[1]) >> 5;//Combines the two bytes and right-shifts by 5 to drop the unused bits, 
                                                //attempting to yield the 11 useful bits (0.125 °C resolution). 
                                                //Because you already stripped the sign bit above, 
                                                //this is effectively treating the number as unsigned magnitude
    //float temperature = (data * 0.125) * (isNeg? -1 : 1); //Scales by 0.125 °C/LSB. Works for positive temperatures with your method, 
                                                        //but is wrong below 0 °C for the reason above
    //Decode as signed two’s-complement (handles sub-zero correctly):
    int16_t t = (int16_t)((raw[0] << 8) | raw[1]);
    t >>= 5; // arithmetic shift
    float temperature = t * 0.125f;


    printf("temperature %.1f\n", temperature);  //Prints with one decimal place
    vTaskDelay(1000/portTICK_PERIOD_MS); //Sleep the task for ~1000 ms. portTICK_PERIOD_MS converts ms to RTOS ticks
    }//Loop/end of app_main
}