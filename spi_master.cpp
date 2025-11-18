// spi_master.cpp : Defines the entry point for the console application.
//

#include "stdafx.h"

#include "..\..\..\common\dln_generic.h"
#include "..\..\..\common\dln_spi_master.h"
#pragma comment(lib, "..\\..\\..\\bin\\dln.lib")


static uint32_t sign_extend_24(uint32_t x)
{
	if (x & 0x00800000)
		x = ~x + 1;// 0xFF000000;
	return (uint32_t)x&0x00FFFFFF;
}



uint8_t writeReadSpi(HDLN device , uint8_t address)
{
	uint8_t input[2], output[2];

	output[0] = address|0x80;
	output[1] = 0xFF;
	DlnSpiMasterReadWrite(device, 0, 2, output, input);
	return input[1];
}
uint8_t writeReadSpiM(HDLN device, uint8_t address, uint8_t* data)
{
	uint8_t input[4], output[4];
	//Apply 16 spi clocks + 8 clock for every byte 
	output[0] = address | 0xC0;
	output[1] = 0xFF;
	output[2] = 0xFF;
	output[3] = 0xFF;
	DlnSpiMasterReadWrite(device, 0, 4, output, data);
	return 0;
}
uint8_t writeSpi(HDLN device, uint8_t address, uint8_t value)
{
	uint8_t output[2];

	output[0] = address;
	output[1] = value;
	DlnSpiMasterWrite(device, 0, 2, output);
	return 0;

}




#define WHOM_I_ADDRESS 0x0F
#define CHIP_ID 0xBD
#define CTRL_REG1 0x20
#define CTRL_REG2 0x21
#define CTRL_REG3 0x22
#define PressOut_H 0x2A
#define PressOut_L 0x29
#define PressOut_XL 0x28
#define TempOut_H 0x2C
#define TempOut_L 0x2B
#define FIFO_CTRL 0x2E
#define FIFO_STATUS 0x2F
#define RES_CONF 0x10
float LPS25HB_ReadTemperature(HDLN device)
{
	int16_t raw;
	uint8_t buf[2];

	float temperature;
	
	buf[0] = writeReadSpi(device, TempOut_L);
	buf[1] = writeReadSpi(device, TempOut_H);
	
	raw = (int32_t)buf[1] << 8 | buf[0];

	temperature = 42.5 + (float)raw / 480; // offset and scale

	return temperature;
}

float LPS25HB_ReadPressure(HDLN device)
{
	uint8_t buf[3];
	int32_t raw;
	float pressure;

	buf[2] =  writeReadSpi(device, PressOut_H);
	buf[1] =  writeReadSpi(device, PressOut_L);
	buf[0] =  writeReadSpi(device, PressOut_XL);

	raw = sign_extend_24(((uint32_t)buf[2] << 16) | ((uint32_t)buf[1] << 8) | buf[0]);
	pressure = (float)raw / 4096; // convert to hPa
	return pressure;
}

float LPS25HB_ReadPressureM(HDLN device, uint8_t* d)
{
	//uint8_t buf[3];
	int32_t raw;
	uint8_t res;
	
	float pressure;

	//buf[2] =  writeReadSpi(device, PressOut_H);
	//buf[1] =  writeReadSpi(device, PressOut_L);
	writeReadSpiM(device, PressOut_XL,d);
	raw = sign_extend_24(((uint32_t)d[3] << 16) | ((uint32_t)d[2] << 8) | d[1]);
	//raw = ((uint32_t)buf[2] << 16) | ((uint32_t)buf[1] << 8) | buf[0]; 
	pressure = (float)raw / 4096; // convert to hPa


	return pressure;
}

void ConfigureLPS25HBONeShot(HDLN device)
{
	// Print received data
	// CTRL_REG1: PD=1 (bit7), BDU=1 (bit2), ODR=12.5Hz (bits6:4=101)
	writeSpi(device, CTRL_REG1, 0x00);
	writeSpi(device, CTRL_REG1, 0x84);
	// CTRL_REG2: Reset Autozero (bit6=0), One Shot (bit1=0)
	writeSpi(device, CTRL_REG2, 0x01);
	uint8_t re = writeReadSpi(device, CTRL_REG2);
	while (re & 0x01)
	{
		printf("One shot started\n");
		re = writeReadSpi(device, CTRL_REG2);
	}

	uint8_t dd[4];
	float presM = LPS25HB_ReadPressureM(device, dd);
	printf("pressureM  %f hpa ------------------------------- %f mmHg \n", presM, presM * 0.750061683f);
}

void ConfigureLPS25HB_FIFOFilter(HDLN device) //reduce power consumption ..
{
	// Print received data
	// CTRL_REG1: PD=1 (bit7), BDU=1 (bit2), ODR=12.5Hz (bits6:4=101)
	writeSpi(device, RES_CONF, 0x05);//AVGT=16,AVGP=32
	writeSpi(device, FIFO_CTRL, 0xC1);//set FIFO mean mode with average on 2 samples or more up to 0xDF
	// CTRL_REG2: Reset Autozero (bit6=0), One Shot (bit1=0)
	writeSpi(device, CTRL_REG2, 0x40);//FIFO enabled decimation disabled 
	writeSpi(device, CTRL_REG1, 0x90);//ODR=1Hz ,power on device

	uint8_t dd[4];
	float presM = LPS25HB_ReadPressureM(device, dd);
	printf("pressureM  %f hpa ------------------------------- %f mmHg \n", presM, presM * 0.750061683f);
}


int _tmain(int argc, _TCHAR* argv[])
{
	// Open device
	HDLN device;
	DlnOpenUsbDevice(&device);
	uint8_t res;
	// Set SPI frequency
	uint32_t frequency;
	DlnSpiMasterSetFrequency(device, 0, 10000000, &frequency);

	// Enable SPI master
	uint16_t conflict;
	DlnSpiMasterEnable(device, 0, &conflict);
	DlnSpiMasterSetFrameSize(device,0, 8);
	// Prepare output buffer
	uint8_t input[10], output[10];
	//for (int i = 0; i < 10; i++) 
		output[0] = 0x8F;//whom i
		output[1] = 0xFF;
	// Perform SPI transaction

		for (int i = 0; i < 1; i++) {
			 res = writeReadSpi(device, WHOM_I_ADDRESS);

			// Print received data
			//printf("Read -: %02x ", res); printf("\n");

			if(res == CHIP_ID)
				printf("Correct CHIP ID detected! 0x%02x\n", res);
			else
				printf("Incorrect CHIP ID detected! 0x%02x\n", res);

			
		}

		
		//reboot device
		res = writeSpi(device, CTRL_REG2, 0x80);
		res = writeReadSpi(device, CTRL_REG2);
		while (res & 0x80)
		{
			printf("Boot...\n");
			res = writeReadSpi(device, CTRL_REG2);
		}
		Sleep(200);
		

		res = writeReadSpi(device, 0x39);
		printf("39h value 0x%02x \n",res);
		res = writeReadSpi(device, 0x3A);
		printf("3Ah value 0x%02x \n", res);

		
		//ConfigureLPS25HB_FIFOFilter(device);
		//Sleep(2000);
		////ConfigureLPS25HBONeShot(device);
		//uint8_t dd[4];
		//float presM = LPS25HB_ReadPressureM(device, dd);
		//printf("pressureM  %f hpa ------------------------------- %f mmHg \n", presM, presM * 0.750061683f);
		//// Disable SPI and close device
		//DlnSpiMasterDisable(device, 0, 0);
		//DlnCloseHandle(device);

		//return 0;



		writeSpi(device, 0x39, 0x50);
		writeSpi(device, 0x3A, 0xFF);

		res = writeReadSpi(device, 0x39);
		printf("39h value 0x%02x \n", res);
		res = writeReadSpi(device, 0x3A);
		printf("3Ah value 0x%02x \n", res);

		// Print received data
		// CTRL_REG1: PD=1 (bit7), BDU=1 (bit2), ODR=12.5Hz (bits6:4=101)
		res = writeSpi(device, CTRL_REG1, 0xB4);

		Sleep(200);
		uint8_t mydata[4];
		for (size_t i = 0; i < 3; i++)
		{
			float pres = LPS25HB_ReadPressure(device);
			printf("pressure  %f hpa ------------------------------- %f mmHg \n", pres, pres * 0.750061683f);
			float presM = LPS25HB_ReadPressureM(device, mydata);
			float temp = LPS25HB_ReadTemperature(device);
			printf("pressureM  %f hpa ------------------------------- %f mmHg \n", presM ,presM* 0.750061683f);
			//printf("\n");//* 0.750061683f
			printf("temperat  %f c ", temp);
			printf("\n");
			Sleep(2000);
		}
		
		
		
	// Disable SPI and close device
	DlnSpiMasterDisable(device, 0, 0);
	DlnCloseHandle(device);

	return 0;
}
