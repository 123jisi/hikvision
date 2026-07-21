#include <stdio.h>
#include <unistd.h>
#include <iostream>
#include <string.h>
#include <pthread.h>
#include "../../include/HCUsbSDK.h"
#include "UsbDemo.h"
#include <errno.h>

using namespace std;
FILE *fd = NULL;

int main(int argc, char* argv[])
{
	UsbDemo Demo;
	if (!Demo.CheckInit())
	{
		return -1;
	}
	Demo.Usage();
	Demo.UsbImplement();
	return -1;
}

UsbDemo::UsbDemo()
	:m_iDevNum(0),
	m_lUserID(USB_INVALID_USERID),
	m_iDevIndex(0),
	m_nTimeout(60),
	m_bUpgrade(FALSE),
	m_lUpgradeHandle(USB_INVALID_UPGRADE_HANDLE),
	m_bResource(FALSE),
    m_iCallBackChannel(-1),
    m_tid(0),
    m_bPreviewAudio(FALSE),
	m_bCaptureAudio(FALSE)
{
	memset(m_aDevInfo, 0, MAX_USB_DEV_LEN);
	memset(&m_struCurUsbLoginInfo, 0, sizeof(m_struCurUsbLoginInfo));
	memset(&m_struUpgradeState, 0, sizeof(m_struUpgradeState));
	memset(m_CamVideoCap, 0, sizeof(m_CamVideoCap));
	memset(m_CamAudioCap, 0, sizeof(m_CamAudioCap));
	m_bResource = TRUE;

}

BOOL UsbDemo::CheckInit()
{
	return m_bResource;
}


void UsbDemo::Usage(void)
{
	printf(
		"Select:\r\n"
		"\t 0.Print Menu.\r\n"
		"\t 1.USB_GetSDKVersion.\r\n"
		"\t 2.USB_Init.\r\n"
		"\t 3.USB_SetLogToFile.\r\n"
		"\t 4.USB_GetDeviceCount.\r\n"
		"\t 5.USB_EnumDevices.\r\n"
		"\t 6.USB_Login.\r\n"
		"\t 7.USB_GET_SYSTEM_DEVICE_INFO.\r\n"
		"\t 8.USB_SET_SYSTEM_REBOOT.\r\n"
		"\t 9.USB_SET_SYSTEM_RESET.\r\n"
		"\t 10.USB_GET_SYSTEM_HARDWARE_SERVER.\r\n"
		"\t 11.USB_SET_SYSTEM_HARDWARE_SERVER.\r\n"
		"\t 12.USB_GET_SYSTEM_LOCALTIME.\r\n"
		"\t 13.USB_SET_SYSTEM_LOCALTIME.\r\n"
		"\t 14.USB_GET_IMAGE_BRIGHTNESS.\r\n"
		"\t 15.USB_SET_IMAGE_BRIGHTNESS.\r\n"
		"\t 16.USB_GET_IMAGE_CONTRAST.\r\n"
		"\t 17.USB_SET_IMAGE_CONTRAST.\r\n"
		"\t 18.USB_UPGRADE.\r\n"
		"\t 19.USB_SET_IMAGE_BACKGROUND_CORRECT.\r\n"
		"\t 20.USB_GET_SYSTEM_DIAGNOSED_DATA.\r\n"
		"\t 21.USB_SET_IMAGE_MANUAL_CORRECT.\r\n"
		"\t 22.USB_GET_IMAGE_ENHANCEMENT.\r\n"
		"\t 23.USB_SET_IMAGE_ENHANCEMENT.\r\n"
		"\t 24.USB_GET_IMAGE_VIDEO_ADJUST.\r\n"
		"\t 25.USB_SET_IMAGE_VIDEO_ADJUST.\r\n"
		"\t 26.USB_GET_THERMOMETRY_BASIC_PARAM.\r\n"
		"\t 27.USB_SET_THERMOMETRY_BASIC_PARAM.\r\n"
		"\t 28.USB_GET_THERMOMETRY_MODE.\r\n"
		"\t 29.USB_SET_THERMOMETRY_MODE.\r\n"
		"\t 30.USB_GET_THERMOMETRY_REGIONS.\r\n"
		"\t 31.USB_SET_THERMOMETRY_REGIONS.\r\n"
		"\t 32.USB_GET_THERMAL_ALG_VERSION.\r\n"
		"\t 33.USB_GET_THERMAL_STREAM_PARAM.\r\n"
		"\t 34.USB_SET_THERMAL_STREAM_PARAM.\r\n"
		"\t 35.USB_GET_TEMPERATURE_CORRECT.\r\n"
		"\t 36.USB_SET_TEMPERATURE_CORRECT.\r\n"
		"\t 37.USB_GET_BLACK_BODY.\r\n"
		"\t 38.USB_SET_BLACK_BODY.\r\n"
		"\t 39.USB_GET_BODYTEMP_COMPENSATION.\r\n"
		"\t 40.USB_SET_BODYTEMP_COMPENSATION.\r\n"
		"\t 41.USB_GET_JPEGPIC_WITH_APPENDDATA.\r\n"
		"\t 42.USB_GET_ROI_MAX_TEMPERATURE_SEARCH.\r\n"
		"\t 43.USB_GET_P2P_PARAM.\r\n"
		"\t 44.USB_SET_P2P_PARAM.\r\n"
		"\t 45.USB_POST_DOUBLE_LIGHTS_CORRECT.\r\n"
		"\t 46.USB_GET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL.\r\n"
		"\t 47.USB_SET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL.\r\n"
		"\t 48.USB_GET_THERMOMETRY_CALIBRATION_FILE.\r\n"
		"\t 49.USB_SET_THERMOMETRY_CALIBRATION_FILE.\r\n"
		"\t 50.GET_UPGRADE_STATES.\r\n"
		"\t 51.USB_STARTPREVIEW.\r\n"
		"\t 52.USB_START_STREAMCALLBACK.\r\n"
		"\t 53.USB_STOP_STREAMCALLBACK.\r\n"
		"\t 54.CUSTOM_DEVICE_LOGOUT.\r\n"
		"\t 55.CUSTOM_CLEANUP.\r\n"
		"\t 57.CUSTOM_CLOSE_UPGRADE.\r\n"
		//"\t 58.CUSTOM_PREVIEW_STABALITY.\r\n"
		"\t 59.CUSTOM_GET_VIDEO_CAP.\r\n"    //59、61、62 直接取流可全部调用
		"\t 60.CUSTOM_GET_AUDIO_CAP Not support.\r\n"
		"\t 61.CUSTOM_GET_VIDEO_PARAM.\r\n"
		"\t 62.CUSTOM_SET_VIDEO_PARAM.\r\n"  //获取视频能力
		"\t Press q to quit...\r\n"
		);
}

void UsbDemo::UsbImplement()
{
	while (TRUE)
	{
		int iIn = CheckBoardInput();
		if (-1 == iIn)
		{
			printf("KeyBoard Input Invalid Parameters or Exit...\r\n");
			return;
		}
		switch (iIn)
		{
            // case CUSTOM_PREVIEW_STABALITY: //预览稳定性
            // {
            //     PreviewStability();
            //     break;
            // }
			case CUSTOM_CLOSE_UPGRADE: //关闭升级 
			{
				CloseUpgradeHandle();
				break;
			}
			case 101: //获取设备数量 枚举 重复调用崩溃
			{
				while (1)
				{
					m_iDevNum = USB_GetDeviceCount();
					printf("DeviceCount %d\r\n", m_iDevNum);
				    if (USB_EnumDevices(m_iDevNum, &m_aDevInfo[0]))
				    {
				        printf("SUCCESS USB_EnumDevices()\r\n");
				        printf("dwVID [%x] dwPID [%x]\r\n", m_aDevInfo[0].dwVID, m_aDevInfo[0].dwPID);
				    }
				    else
				    {
				    	printf("Failed usb_enumdevices !");
				    }
    			}
				break;
			}
			case 102: //重复枚举获取 配置时间  图像亮度
			{
				while(1)
				{
					// GetSystemLocalTime();
					// SetSystemLocalTime();
					GetImageBrightness();
					usleep(100);
					SetImageBrightness();
				}
				break;
			}
			case 103: //登陆登出枚举
			{

				//for (int i = 1; i < 100000; ++i)
				while(1)
				{
					char szUserName[MAX_USERNAME_LEN] = { 0 };
					char szPassword[MAX_PASSWORD_LEN] = { 0 };
					USB_DEVICE_INFO struUsbDeviceInfo = { 0 };
					USB_DEVICE_REG_RES struDeviceRegRes = { 0 };
					struUsbDeviceInfo.dwSize = sizeof(USB_DEVICE_INFO);
					memcpy(&struUsbDeviceInfo, &m_aDevInfo[0], sizeof(USB_DEVICE_INFO));

					memset(&m_struCurUsbLoginInfo, 0, sizeof(m_struCurUsbLoginInfo));
					m_struCurUsbLoginInfo.dwSize = sizeof(USB_USER_LOGIN_INFO);
					m_struCurUsbLoginInfo.dwTimeout = 5000;
					m_struCurUsbLoginInfo.dwVID = struUsbDeviceInfo.dwVID;
					m_struCurUsbLoginInfo.dwPID = struUsbDeviceInfo.dwPID;

					memcpy(m_struCurUsbLoginInfo.szSerialNumber, struUsbDeviceInfo.szSerialNumber, MAX_SERIAL_NUMBER_LEN);
					memcpy(m_struCurUsbLoginInfo.szUserName, szUserName, MAX_USERNAME_LEN);
					memcpy(m_struCurUsbLoginInfo.szPassword, szPassword, MAX_PASSWORD_LEN);

					struDeviceRegRes.dwSize = sizeof(struDeviceRegRes);

					
					LONG lUserID = USB_Login(&m_struCurUsbLoginInfo, &struDeviceRegRes);
					//printf("m_lUserID = [%d]\r\n", m_lUserID);
					if (USB_INVALID_USERID == lUserID)
					{
						DWORD dwError = USB_GetLastError();
						printf("FAILED USB_Login() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
					}
					else
					{
						printf("SUCCESS USB_Login() \r\nDevice Register Information:\r\n Deviec Name:%s\r\n Device Serial Number:%s\r\n", struDeviceRegRes.szDeviceName, struDeviceRegRes.szSerialNumber);
						printf("error code [%d]\r\n", USB_GetLastError()); //缺陷测试
					}
					usleep(500);
			        if (!USB_Logout(lUserID))
			        {
			        	printf("Logout Failed\r\n");
			        }
			        else
			        {
			        	printf("Logout SUCCESS\r\n");
			        }
				}
				break;
			}

			case 104:    //重复取流用例
			{
				while(1)
				{

				    USB_CONFIG_INPUT_INFO struConfigInputInfo2 = { 0 };
				    USB_CONFIG_OUTPUT_INFO struConfigOutputInfo2 = { 0 };
				    USB_VIDEO_PARAM struVideoParam = { 0 };
				    // struConfigOutputInfo2.lpOutBuffer = &struVideoParam;
				    // struConfigOutputInfo2.dwOutBufferSize = sizeof(struVideoParam);
				    // if (USB_GetDeviceConfig(m_lUserID, USB_GET_VIDEO_PARAM, &struConfigInputInfo2, &struConfigOutputInfo2))
				    // {
				    //     printf("SUCCESS USB_GetDeviceConfig()  USB_GET_VIDEO_PARAM\r\n");
				    // }
				    // else
				    // {
				    //     printf("failed USB_GetDeviceConfig() USB_GET_VIDEO_PARAM err[%d]\r\n", USB_GetLastError());
				    //     USB_Logout(m_lUserID);
				    //     USB_Cleanup();
				    //     sleep(1);
				    //     return;
				    // }

				    struVideoParam.dwFramerate = 30;
				    struVideoParam.dwWidth = 640;   //前端参数配置
				    struVideoParam.dwHeight = 480;
				    // struVideoParam.dwWidth = 240;   //热成像参数配置
				    // struVideoParam.dwHeight = 320;
				    struVideoParam.dwVideoFormat = 101;
				    memset(&struConfigInputInfo2, 0, sizeof(struConfigInputInfo2));
				    memset(&struConfigOutputInfo2, 0, sizeof(struConfigOutputInfo2));
				    struConfigInputInfo2.lpInBuffer = &struVideoParam;
				    struConfigInputInfo2.dwInBufferSize = sizeof(struVideoParam);
				    printf("StreamCallback m_lUserID [%d]", m_lUserID);
				    if (USB_SetDeviceConfig(m_lUserID, USB_SET_VIDEO_PARAM, &struConfigInputInfo2, &struConfigOutputInfo2))
				    {
				        printf("SUCCESS USB_SetDeviceConfig()  USB_SET_VIDEO_PARAM\r\n");
				    }
				    else
				    {
				        printf("failed USB_SetDeviceConfig() USB_SET_VIDEO_PARAM err[%d]\r\n", USB_GetLastError());
				        USB_Logout(m_lUserID);
				        USB_Cleanup();
				        sleep(1);
				        return;
				    }

				    //启动码流回调
				    USB_STREAM_CALLBACK_PARAM struDecCbInfo = { 0 };
				    struDecCbInfo.dwStreamType = 105;
				    struDecCbInfo.pUser = this;
				    struDecCbInfo.funcStreamCallBack = fnStreamCallBack(DeviceCallBack);
				    struDecCbInfo.dwSize = sizeof(struDecCbInfo);
				    m_iCallBackChannel = USB_StartStreamCallback(m_lUserID, &struDecCbInfo);
				    printf("m_iCallBackChannel1[%d].\r\n", m_iCallBackChannel);
				    // m_iCallBackChannel = USB_StartStreamCallback(m_lUserID, &struDecCbInfo);
				    // printf("m_iCallBackChannel2[%d].\r\n", m_iCallBackChannel);


				    //printf("iCallBackChannel[%d]\r\n", iCallBackChannel);
				    if (m_iCallBackChannel < 0)
				    {
				    	printf("Set Device Stream Callback Parameters Failed, errorcode [%d]\r\n", USB_GetLastError());
				    	return;
				    }
				    printf("USB_StartStreamCallback()\r\n");


				    //取流10秒
				    for (int i = 0; i < 10; ++i)
				    {
				    	/* code */
				    	printf("syserr [%d]\r\n", errno);
				    	sleep(1);
				    }


				    if (!USB_StopChannel(m_lUserID, m_iCallBackChannel))
				    {
				        printf("USB_StopChannel Failed, errorcode [%d]\r\n", USB_GetLastError());
				    }
				    sleep(1);
				}
				break;
			}


			// void UsbDemo::PreviewStability()
			// {
			//     //不停的循环所有流程
			//     while (true)
			//     {
			//         //初始化
			//         if (!USB_Init())
			//         {
			//             DWORD dwError = USB_GetLastError();
			//             printf("FAILED USB_Init() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
			//         }
			//         else
			//         {
			//             printf("SUCCESS USB_Init()\r\n");
			//         }

			//         //开启日志
			//         char* szLogPath = "./USBSDKLog";
			//         if (!USB_SetLogToFile(3, szLogPath, TRUE))
			//         {
			//             DWORD dwError = USB_GetLastError();
			//             printf("FAILED USB_SetLogToFile() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
			//             USB_Cleanup();
			//             sleep(1);
			//             break;
			//         }
			//         else
			//         {
			//             printf("SUCCESS USB_SetLogToFile()\r\n");
			//         }

			//         //获取设备数量
			//         int iDevNum = USB_GetDeviceCount();
			//         printf("DeviceCount %d\r\n", iDevNum);
			//         if (0 == iDevNum)
			//         {
			//             USB_Cleanup();
			//             sleep(1);
			//             break;
			//         }

			//         //枚举设备信息
			//         USB_DEVICE_INFO pDevInfoList[8];
			//         if (USB_EnumDevices(iDevNum, pDevInfoList))
			//         {
			//             printf("SUCCESS USB_EnumDevices()\r\n");
			//             printf("dwVID [%x] dwPID [%x]\r\n", pDevInfoList[0].dwVID, pDevInfoList[0].dwPID);
			//         }
			//         else
			//         {
			//             printf("failed USB_EnumDevices()  err[%d]\r\n", USB_GetLastError());
			//             USB_Cleanup();
			//             sleep(1);
			//             break;
			//         }

			//         //登录设备
			//         char szUserName[MAX_USERNAME_LEN] = { 0 };
			//         char szPassword[MAX_PASSWORD_LEN] = { 0 };

			//         USB_DEVICE_REG_RES struDeviceRegRes = { 0 };
			//         struDeviceRegRes.dwSize = sizeof(struDeviceRegRes);

			//         USB_DEVICE_INFO struUsbDeviceInfo = { 0 };
			//         struUsbDeviceInfo.dwSize = sizeof(USB_DEVICE_INFO);
			//         memcpy(&struUsbDeviceInfo, &pDevInfoList[0], sizeof(USB_DEVICE_INFO));

			//         USB_USER_LOGIN_INFO struCurUsbLoginInfo = { 0 };
			//         struCurUsbLoginInfo.dwSize = sizeof(USB_USER_LOGIN_INFO);
			//         struCurUsbLoginInfo.dwTimeout = 5000;
			//         struCurUsbLoginInfo.dwVID = struUsbDeviceInfo.dwVID;
			//         struCurUsbLoginInfo.dwPID = struUsbDeviceInfo.dwPID;

			//         memcpy(struCurUsbLoginInfo.szSerialNumber, struUsbDeviceInfo.szSerialNumber, MAX_SERIAL_NUMBER_LEN);
			//         memcpy(struCurUsbLoginInfo.szUserName, szUserName, MAX_USERNAME_LEN);
			//         memcpy(struCurUsbLoginInfo.szPassword, szPassword, MAX_PASSWORD_LEN);

			//         int lUserID = USB_Login(&struCurUsbLoginInfo, &struDeviceRegRes);
			//         printf("lUserID = [%d]\r\n", lUserID);
			//         if (USB_INVALID_USERID == lUserID)
			//         {
			//             DWORD dwError = USB_GetLastError();
			//             printf("FAILED USB_Login() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
			//             USB_Cleanup();
			//             sleep(1);
			//             break;
			//         }
			//         else
			//         {
			//             printf("SUCCESS USB_Login() \r\nDevice Register Information:\r\n Deviec Name:%s\r\n Device Serial Number:%s\r\n", struDeviceRegRes.szDeviceName, struDeviceRegRes.szSerialNumber);
			//             printf("error code [%d]\r\n", USB_GetLastError()); //缺陷测试
			//         }

			//         //参数配置
			//         USB_CONFIG_INPUT_INFO struConfigInputInfo1 = { 0 };
			//         USB_CONFIG_OUTPUT_INFO struConfigOutputInfo1 = { 0 };
			//         memset(&struConfigInputInfo1, 0, sizeof(struConfigInputInfo1));
			//         memset(&struConfigOutputInfo1, 0, sizeof(struConfigOutputInfo1));
			//         USB_VIDEO_CAPACITY m_CamVideo1Cap[100];
			//         memset(&m_CamVideo1Cap, 0, sizeof(m_CamVideo1Cap));
			//         struConfigOutputInfo1.lpOutBuffer = &m_CamVideo1Cap;
			//         struConfigOutputInfo1.dwOutBufferSize = sizeof(m_CamVideo1Cap);
			//         if (USB_GetDeviceConfig(lUserID, USB_GET_VIDEO_CAP, &struConfigInputInfo1, &struConfigOutputInfo1))
			//         {
			//             printf("SUCCESS USB_GetDeviceConfig()  USB_GET_VIDEO_CAP\r\n");
			//         }
			//         else
			//         {
			//             printf("failed USB_GetDeviceConfig() USB_GET_VIDEO_CAP err[%d]\r\n", USB_GetLastError());
			//             USB_Logout(lUserID);
			//             USB_Cleanup();
			//             sleep(1);
			//             break;
			//         }

			//         USB_CONFIG_INPUT_INFO struConfigInputInfo2 = { 0 };
			//         USB_CONFIG_OUTPUT_INFO struConfigOutputInfo2 = { 0 };
			//         memset(&struConfigInputInfo2, 0, sizeof(struConfigInputInfo2));
			//         memset(&struConfigOutputInfo2, 0, sizeof(struConfigOutputInfo2));
			//         USB_VIDEO_PARAM struVideoParam = { 0 };
			//         struConfigOutputInfo2.lpOutBuffer = &struVideoParam;
			//         struConfigOutputInfo2.dwOutBufferSize = sizeof(struVideoParam);
			//         if (USB_GetDeviceConfig(lUserID, USB_GET_VIDEO_PARAM, &struConfigInputInfo2, &struConfigOutputInfo2))
			//         {
			//             printf("SUCCESS USB_GetDeviceConfig()  USB_GET_VIDEO_PARAM\r\n");
			//         }
			//         else
			//         {
			//             printf("failed USB_GetDeviceConfig() USB_GET_VIDEO_PARAM err[%d]\r\n", USB_GetLastError());
			//             USB_Logout(lUserID);
			//             USB_Cleanup();
			//             sleep(1);
			//             break;
			//         }

			//         struVideoParam.dwFramerate = m_CamVideo1Cap[0].lFrameRates[0];
			//         struVideoParam.dwWidth = m_CamVideo1Cap[0].dwWidth;
			//         struVideoParam.dwHeight = m_CamVideo1Cap[0].dwHeight;
			//         struVideoParam.dwParamType = m_CamVideo1Cap[0].nType;
			//         struVideoParam.dwVideoFormat = 101;
			//         struConfigInputInfo2.lpInBuffer = &struVideoParam;
			//         struConfigInputInfo2.dwInBufferSize = sizeof(struVideoParam);
			//         if (USB_SetDeviceConfig(lUserID, USB_SET_VIDEO_PARAM, &struConfigInputInfo2, &struConfigOutputInfo2))
			//         {
			//             printf("SUCCESS USB_SetDeviceConfig()  USB_SET_VIDEO_PARAM\r\n");
			//         }
			//         else
			//         {
			//             printf("failed USB_SetDeviceConfig() USB_SET_VIDEO_PARAM err[%d]\r\n", USB_GetLastError());
			//             USB_Logout(lUserID);
			//             USB_Cleanup();
			//             sleep(1);
			//             break;
			//         }
			   
			//         //更新需要设置的参数
			//         //USB_CONFIG_INPUT_INFO struConfigInputInfo3 = { 0 };
			//         //USB_CONFIG_OUTPUT_INFO struConfigOutputInfo3 = { 0 };
			//         //USB_SRC_STREAM_CFG struSrcStreamCfg = { 0 };
			//         //struSrcStreamCfg.dwStreamType = 105;
			//         //struSrcStreamCfg.bUseAudio = 0;
			//         //memset(&struConfigInputInfo3, 0, sizeof(struConfigInputInfo3));
			//         //memset(&struConfigOutputInfo3, 0, sizeof(struConfigOutputInfo3));
			//         //struConfigInputInfo3.lpInBuffer = &struSrcStreamCfg;
			//         //struConfigInputInfo3.dwInBufferSize = sizeof(struSrcStreamCfg);
			//         //if (USB_SetDeviceConfig(lUserID, USB_SET_SRC_STREAM_TYPE, &struConfigInputInfo3, &struConfigOutputInfo3))
			//         //{
			//         //    printf("SUCCESS USB_SetDeviceConfig()  USB_SET_SRC_STREAM_TYPE\r\n");
			//         //}
			//         //else
			//         //{
			//         //    printf("failed USB_SetDeviceConfig() USB_SET_SRC_STREAM_TYPE err[%d]\r\n", USB_GetLastError());
			//         //    USB_Logout(lUserID);
			//         //    USB_Cleanup();
			//         //    sleep(1);
			//         //    break;
			//         //}

			//         //方便查看接口调用情况
			//         sleep(1);

			//         //启动码流回调
			//         USB_STREAM_CALLBACK_PARAM struDecCbInfo = { 0 };
			//         struDecCbInfo.dwStreamType = 105;
			//         struDecCbInfo.pUser = this;
			//         struDecCbInfo.funcStreamCallBack = fnStreamCallBack(DeviceCallBack);
			//         struDecCbInfo.dwSize = sizeof(struDecCbInfo);
			//         int iCallBackChannel = USB_StartStreamCallback(lUserID, &struDecCbInfo);
			//         printf("iCallBackChannel[%d].\r\n", iCallBackChannel);
			//         if (iCallBackChannel < 0)
			//         {
			//             printf("Set Device Stream Callback Parameters Failed, errorcode [%d]\r\n", USB_GetLastError());
			//             USB_Logout(lUserID);
			//             USB_Cleanup();
			//             sleep(1);
			//             break;
			//         }
			        
			//         //取流10秒
			//         sleep(10);

			//         if (!USB_StopChannel(lUserID, iCallBackChannel))
			//         {
			//             printf("Set Device Stream Callback Parameters Failed, errorcode [%d]\r\n", USB_GetLastError());
			//         }

			//         USB_Logout(lUserID);
			//         USB_Cleanup();
			//     }

			// }
			case CUSTOM_CLEANUP: //反初始化
			{	
				if (!USB_Cleanup())
				{
					printf("usb_cleanup failed. Error code [%d]\r\n", USB_GetLastError());
				}
				else
				{
					printf("usb_cleanup success.\r\n");
				}
				break;
			}
			case CUSTOM_PRINT_MENU:
			{
				Usage();
				break;
			}
			case CUSTOM_GET_SDK_VERSION: //打印SDK版本号
			{
				unsigned int dwVersion = USB_GetSDKVersion();
				printf("HCUSBSDK V%d.%d.%d.%d\r\n", (0xff000000 & dwVersion) >> 24, (0x00ff0000 & dwVersion) >> 16, (0x0000ff00 & dwVersion) >> 8, (0x000000ff & dwVersion));//%.d,0x0000ff & dwVersion,build NO. do not expose
				break;
			}
			case CUSTOM_USB_INIT: //SDK初始化
			{
				if (!USB_Init())
				{
					DWORD dwError = USB_GetLastError();
					printf("FAILED USB_Init() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
				}
				else
				{
					printf("SUCCESS USB_Init()\r\n");
				}
				break;
			}
			case CUSTOM_SET_LOGTOFILE: //开启SDK日志
			{
				char* szLogPath = "./USBSDKLog";
				if (!USB_SetLogToFile(3, szLogPath, TRUE))
				{
					DWORD dwError = USB_GetLastError();
					printf("FAILED USB_SetLogToFile() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
				}
				else
				{
					printf("SUCCESS USB_SetLogToFile()\r\n");
				}
				break;
			}
			case CUSTOM_GET_DEVICE_COUNT: //获取设备数量
			{
				m_iDevNum = USB_GetDeviceCount();
				printf("DeviceCount %d\r\n", m_iDevNum);
				break;
			}
			case CUSTOM_ENUM_DEVICE: //枚举设备信息
			{
				FuncEnumDevices();
				break;
			}
			case CUSTOM_LOGIN_DEVICE: //登陆设备
			{
				FuncLoginDevices();

				break;
			}
			case CUSTOM_GET_SYSTEM_DEVICE_INFO: //获取设备信息
			{
				GetSystemDeviceInfo();

				break;
			}
			case CUSTOM_SET_SYSTEM_REBOOT: //设备重启
			{
				SetSystemReboot();

				break;
			}
			case CUSTOM_SET_SYSTEM_RESET: //恢复默认
			{
				SetSystemReset();
				break;
			}
			case CUSTOM_GET_SYSTEM_HARDWARE_SERVER: // 获取硬件服务参数
			{
				GetSystemHardwareServer();

				break;
			}
			case CUSTOM_SET_SYSTEM_HARDWARE_SERVER: // 设置硬件服务参数
			{
				SetSystemHardwareServer();

				break;
			}
			case CUSTOM_GET_SYSTEM_LOCALTIME: //获取系统本地时间
			{
				GetSystemLocalTime();

				break;
			}
			case CUSTOM_SET_SYSTEM_LOCALTIME: //设置系统本地时间
			{
				SetSystemLocalTime();

				break;
			}
			case CUSTOM_GET_IMAGE_BRIGHTNESS: //获取图像亮度参数
			{
				GetImageBrightness();

				break;
			}
			case CUSTOM_SET_IMAGE_BRIGHTNESS: //设置图像亮度参数
			{
				SetImageBrightness();

				break;
			}
			case CUSTOM_GET_IMAGE_CONTRAST: //获取图像对比度参数
			{
				GetImageContrast();

				break;
			}
			case CUSTOM_SET_IMAGE_CONTRAST: //设置图像对比度参数
			{
				SetImageContrast();

				break;
			}
			case CUSTOM_SET_SYSTEM_UPDATE_FIRMWARE: // 设备升级
			{
				SetSystemUpdateFirmware();
				GetDeviceUpgradeState();
				break;
			}
			case CUSTOM_SET_IMAGE_BACKGROUND_CORRECT: //一键背景校正
			{
				SetImageBackgroundCorrect();

				break;
			}
			case CUSTOM_GET_SYSTEM_DIAGNOSED_DATA: //诊断信息导出
			{
				GetSystemDiagnoseData();

				break;
			}
			case CUSTOM_SET_IMAGE_MANUAL_CORRECT: //一键手动校正
			{
				SetImageManualCorrect();

				break;
			}
			case CUSTOM_GET_IMAGE_ENHANCEMENT: // 获取图像增强参数
			{
				GetImageEnhance();

				break;
			}
			case CUSTOM_SET_IMAGE_ENHANCEMENT: //设置图像增强参数
			{
				SetImageEnhancement();
				break;
			}
			case CUSTOM_GET_IMAGE_VIDEO_ADJUST: //获取视频调整参数
			{
				GetImageVideoAdjust();

				break;
			}
			case CUSTOM_SET_IMAGE_VIDEO_ADJUST: //设置视频调整参数
			{
				SetImageVideoAdjust();

				break;
			}
			case CUSTOM_GET_THERMOMETRY_BASIC_PARAM: // 获取测温基本参数
			{
				GetThermometryBasicParam();

				break;
			}
			case CUSTOM_SET_THERMOMETRY_BASIC_PARAM: // 设置测温基本参数
			{
				SetThermometryBasicParam();

				break;
			}
			case CUSTOM_GET_THERMOMETRY_MODE: //获取测温模式
			{
				GetThermometryMode();

				break;
			}
			case CUSTOM_SET_THERMOMETRY_MODE: //设置测温模式
			{
				SetThermometryMode();

				break;
			}
			case CUSTOM_GET_THERMOMETRY_REGIONS: // 获取测温规则参数
			{
				GetThermometryRegions();

				break;
			}
			case CUSTOM_SET_THERMOMETRY_REGIONS: //设置测温规则参数
			{
				SetThermometryRegions();
				break;
			}
			case CUSTOM_GET_THERMAL_ALG_VERSION: //获取热成像相关算法版本信息
			{
				GetThermalAlgVersion();

				break;
			}
			case CUSTOM_GET_THERMAL_STREAM_PARAM: // 获取热成像码流参数
			{
				GetThermalStreamParam();

				break;
			}
			case CUSTOM_SET_THERMAL_STREAM_PARAM: // 设置热成像码流参数
			{
				SetThermalStreamParam();

				break;
			}
			case CUSTOM_GET_TEMPERATURE_CORRECT: //获取测温修正参数
			{
				GetTemperatureCorrect();

				break;
			}
			case CUSTOM_SET_TEMPERATURE_CORRECT: //设置测温修正参数
			{
				SetTemperatureCorrect();
				break;
			}
			case CUSTOM_GET_BLACK_BODY: //获取黑体参数
			{
				GetBlackBody();
				break;
			}
			case CUSTOM_SET_BLACK_BODY: //设置黑体参数
			{
				SetBlackBody();

                break;
            }
			case CUSTOM_GET_BODYTEMP_COMPENSATION: // 获取体温补偿参数
            {
                GetBodytempCompensation();

                break;
            }
            case CUSTOM_SET_BODYTEMP_COMPENSATION: //设置体温补偿参数
            {
                SetBodytempCompensation();
                break;
            }
            case CUSTOM_GET_JPEGPIC_WITH_APPENDDATA: // 获取热图
            {
                GetJpegpicWithAppenddata();
                break;
            }
            case CUSTOM_GET_ROI_MAX_TEMPERATURE_SEARCH: //roi最高温信息查询
            {
                GetRoiMaxTemperatureSearch();

                break;
            }
            case CUSTOM_GET_P2P_PARAM: //获取全屏测温参数
            {
                GetP2PParam();

                break;
            }
            case CUSTOM_SET_P2P_PARAM: //设置全屏测温参数
            {
                SetP2PParam();

                break;
            }
            case CUSTOM_POST_DOUBLE_LIGHTS_CORRECT: //双光校准
            {
                PostDoubleLightsCorrect();
                break;
            }
            case CUSTOM_GET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL: //获取双光校准坐标控制参数
            {
                GetDoubleLightsCorrectPointsCtrl();

                break;
            }
            case CUSTOM_SET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL: //设置双光校准坐标控制参数
            {
                SetDoubleLightsCorrectPointCtrl();

                break;
            }
            case CUSTOM_GET_THERMOMETRY_CALIBRATION_FILE: //测温标定文件导出
            {
                GetThermometryCalibrationFile();
                break;
            }
            case CUSTOM_SET_THERMOMETRY_CALIBRATION_FILE: //测温标定文件导入
            {
                SetThermometryCalibrationFile();
                break;
            }
            case CUSTOM_GET_DEVICE_UPGRADE_STATE:  // 获取设备升级状态
            {
            	GetDeviceUpgradeState();
				//pthread_create(&m_tid, NULL, GetDeviceUpgradeState,NULL);
                break;
            }
            // case CUSTOM_USBSDK_PREVIEW:
            // {
            //     UsbPreview();
            //     break;
            // }
            case CUSTOM_START_STREAM_CALLBACK:
            {
                UsbStartStreamCallback();
                //UsbStopStreamCallback();
                break;
            }
            case CUSTOM_STOP_STREAM_CALLBACK:
            {
                UsbStopStreamCallback();
                break;
            }
            case CUSTOM_DEVICE_LOGOUT:
            {
                DeviceLogout();
                break;
            }

//############################################
			case CUSTOM_GET_VIDEO_CAP: //59.USB_GET_VIDEO_CAP
			{
				GetCamVideoCap();
				break;
			}
			// case CUSTOM_GET_AUDIO_CAP: // 60.USB_GET_AUDIO_CAP  不支持
			// {
			// 	GetCamAudioCap();
			// 	break;
			// }
			case CUSTOM_GET_VIDEO_PARAM: // 61.CUSTOM_GET_VIDEO_PARAM
			{
				UsbGetVideoParam();
				break;
			}
			case CUSTOM_SET_VIDEO_PARAM: // 62.CUSTOM_SET_VIDEO_PARAM.
			{
				UsbSetVideoParam();
				break;
			}			
			// case CUSTOM_SET_SRC_STREAM_TYPE: // 63.CUSTOM_SET_SRC_STREAM_TYPE. 不支持  
			// {
			// 	UsbSetSrcStreamType();
			// 	break;
			// }			
			// case CUSTOM_SET_AUDIO_PARAM: // 64.CUSTOM_SET_AUDIO_PARAM.  不支持
			// {
			// 	UsbSetAudioParam();
			// 	break;
			// }
                break;
            default:
            {
                printf("FAILED Unsupported\r\n");
                break;
            }
        }
    }
}

void UsbDemo::FuncEnumDevices()
{
    if (0 == m_iDevNum)
    {
        printf("FAILED USB_EnumDevices()  DeviceCount %d\r\n", m_iDevNum);
        return;
    }
    if (USB_EnumDevices(m_iDevNum, &m_aDevInfo[0]))
    {
        printf("SUCCESS USB_EnumDevices()\r\n");
        printf("dwVID [%x] dwPID [%x]\r\n", m_aDevInfo[0].dwVID, m_aDevInfo[0].dwPID);
    }
    else
    {
        printf("failed USB_EnumDevices()  err[%d]\r\n", USB_GetLastError());
    }
}

void UsbDemo::FuncLoginDevices()
{
	char szUserName[MAX_USERNAME_LEN] = { 0 };
	char szPassword[MAX_PASSWORD_LEN] = { 0 };
	USB_DEVICE_INFO struUsbDeviceInfo = { 0 };
	USB_DEVICE_REG_RES struDeviceRegRes = { 0 };

	struUsbDeviceInfo.dwSize = sizeof(USB_DEVICE_INFO);
	memcpy(&struUsbDeviceInfo, &m_aDevInfo[m_iDevIndex], sizeof(USB_DEVICE_INFO));

	memset(&m_struCurUsbLoginInfo, 0, sizeof(m_struCurUsbLoginInfo));
	m_struCurUsbLoginInfo.dwSize = sizeof(USB_USER_LOGIN_INFO);
	m_struCurUsbLoginInfo.dwTimeout = 5000;
	m_struCurUsbLoginInfo.dwVID = struUsbDeviceInfo.dwVID;
	m_struCurUsbLoginInfo.dwPID = struUsbDeviceInfo.dwPID;

	memcpy(m_struCurUsbLoginInfo.szSerialNumber, struUsbDeviceInfo.szSerialNumber, MAX_SERIAL_NUMBER_LEN);
	memcpy(m_struCurUsbLoginInfo.szUserName, szUserName, MAX_USERNAME_LEN);
	memcpy(m_struCurUsbLoginInfo.szPassword, szPassword, MAX_PASSWORD_LEN);

	struDeviceRegRes.dwSize = sizeof(struDeviceRegRes);

	
	m_lUserID = USB_Login(&m_struCurUsbLoginInfo, &struDeviceRegRes);
	printf("Login m_lUserID = [%d]\r\n", m_lUserID);
	if (USB_INVALID_USERID == m_lUserID)
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_Login() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_Login() \r\nDevice Register Information:\r\n Deviec Name:%s\r\n Device Serial Number:%s\r\n", struDeviceRegRes.szDeviceName, struDeviceRegRes.szSerialNumber);
		printf("error code [%d]\r\n", USB_GetLastError()); //缺陷测试
	}
	// sleep(1);  //测试用例
	// if (!USB_Logout(3))
	// {
	// 	DWORD dwError = USB_GetLastError();
	// 	printf("FAILED USB_Logout() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	// }
	// else
	// {
	// 	printf("SUCCESS Logout\r\n");
	// }
	// if (!USB_Logout(m_lUserID))
	// {
	// 	DWORD dwError = USB_GetLastError();
	// 	printf("FAILED USB_Logout() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	// }
	// else
	// {
	// 	printf("SUCCESS Logout\r\n");
	// }
}

void UsbDemo::GetSystemDeviceInfo()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_SYSTEM_DEVICE_INFO struSysDevInfo = { 0 };

	struSysDevInfo.dwSize = sizeof(struSysDevInfo);
	struConfigOutputInfo.lpOutBuffer = &struSysDevInfo;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struSysDevInfo);
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_SYSTEM_DEVICE_INFO, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_SYSTEM_DEVICE_INFO ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_GET_SYSTEM_DEVICE_INFO byDeviceType[%s] byEncoderVersion[%s]  byFirmwareVersion[%s] byHardwareVersion[%s] byProtocolVersion[%s]\r\n",
			struSysDevInfo.byDeviceType, struSysDevInfo.byEncoderVersion, struSysDevInfo.byFirmwareVersion, struSysDevInfo.byHardwareVersion, struSysDevInfo.byProtocolVersion);
	}
}

void UsbDemo::SetSystemReboot()
{
	if (!USB_Control(m_lUserID, USB_SET_SYSTEM_REBOOT, NULL))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_SYSTEM_REBOOT ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_SET_SYSTEM_REBOOT\r\n");
	}
}

void UsbDemo::SetSystemReset()
{
	if (!USB_Control(m_lUserID, USB_SET_SYSTEM_RESET, NULL))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_SYSTEM_RESET ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_SET_SYSTEM_RESET\r\n");
	}
}

void UsbDemo::GetSystemHardwareServer()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_SYSTEM_HARDWARE_SERVER struHardware = { 0 };

	struHardware.dwSize = sizeof(struHardware);
	struConfigOutputInfo.lpOutBuffer = &struHardware;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struHardware);
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_SYSTEM_HARDWARE_SERVER, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_SYSTEM_HARDWARE_SERVER ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_GET_SYSTEM_HARDWARE_SERVER byUsbMode[%d]\r\n", struHardware.byUsbMode);
	}
}

void UsbDemo::SetSystemHardwareServer()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_SYSTEM_HARDWARE_SERVER struHardware = { 0 };

	struHardware.dwSize = sizeof(struHardware);
	struHardware.byUsbMode = 1; //设置为uvc模式
	struConfigInputInfo.lpInBuffer = &struHardware;
	struConfigInputInfo.dwInBufferSize = sizeof(struHardware);
	if (!USB_SetDeviceConfig(m_lUserID, USB_SET_SYSTEM_HARDWARE_SERVER, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_SYSTEM_HARDWARE_SERVER ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_SET_SYSTEM_HARDWARE_SERVER byUsbMode[%d]\r\n", struHardware.byUsbMode);
	}
}

void UsbDemo::GetSystemLocalTime()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_SYSTEM_LOCALTIME struSysTime = { 0 };

	struSysTime.dwSize = sizeof(struSysTime);
	struConfigOutputInfo.lpOutBuffer = &struSysTime;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struSysTime);
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_SYSTEM_LOCALTIME, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_SYSTEM_LOCALTIME ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_GET_SYSTEM_LOCALTIME time[%d-%d-%d %d:%d:%d.%d]\r\n",
			struSysTime.wYear, struSysTime.byMonth, struSysTime.byDay, struSysTime.byHour, struSysTime.byMinute, struSysTime.bySecond, struSysTime.wMillisecond);
	}
}

void UsbDemo::SetSystemLocalTime()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_SYSTEM_LOCALTIME struSysTime = { 0 };

	//GetLocalTime(&sys);
	//linux下wMillisecond为0； 
	time_t tNow = time(NULL);
	struct tm *pLocalTime = NULL;
	pLocalTime = localtime(&tNow);
	struSysTime.wYear = pLocalTime->tm_year + 1900;
	struSysTime.byMonth = pLocalTime->tm_mon + 1;
	struSysTime.byDay = pLocalTime->tm_wday;
	struSysTime.byHour = pLocalTime->tm_hour;
	struSysTime.byMinute = pLocalTime->tm_min;
	struSysTime.bySecond = pLocalTime->tm_sec;
	struSysTime.wMillisecond = 0;
	struSysTime.byExternalTimeSourceEnabled = 0; //关闭外部校时
	struSysTime.dwSize = sizeof(struSysTime);
	struConfigInputInfo.lpInBuffer = &struSysTime;
	struConfigInputInfo.dwInBufferSize = sizeof(struSysTime);
	if (!USB_SetDeviceConfig(m_lUserID, USB_SET_SYSTEM_LOCALTIME, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_SYSTEM_LOCALTIME ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_SET_SYSTEM_LOCALTIME time[%d-%d-%d %d:%d:%d.%d]\r\n",
			struSysTime.wYear, struSysTime.byMonth, struSysTime.byDay, struSysTime.byHour, struSysTime.byMinute, struSysTime.bySecond, struSysTime.wMillisecond);
	}
}

void UsbDemo::GetImageBrightness()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_IMAGE_BRIGHTNESS struImageBrightness = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);
	struConfigOutputInfo.lpOutBuffer = &struImageBrightness;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struImageBrightness);
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_IMAGE_BRIGHTNESS, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_IMAGE_BRIGHTNESS ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_GET_IMAGE_BRIGETNESS dwBrightness[%d]\r\n", struImageBrightness.dwBrightness);
	}
}

void UsbDemo::SetImageBrightness()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_IMAGE_BRIGHTNESS struImageBrightness = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struImageBrightness.dwBrightness = 50; //亮度50
	struConfigInputInfo.lpInBuffer = &struImageBrightness;
	struConfigInputInfo.dwInBufferSize = sizeof(struImageBrightness);
	if (!USB_GetDeviceConfig(m_lUserID, USB_SET_IMAGE_BRIGHTNESS, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_IMAGE_BRIGHTNESS ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_SET_IMAGE_BRIGHTNESS dwBrightness[%d]\r\n", struImageBrightness.dwBrightness);
	}
}

void UsbDemo::GetImageContrast()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_IMAGE_CONTRAST struImageContrast = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);
	struConfigOutputInfo.lpOutBuffer = &struImageContrast;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struImageContrast);
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_IMAGE_CONTRAST, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_IMAGE_CONTRAST ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_GET_IMAGE_CONTRAST dwContrast[%d]\r\n", struImageContrast.dwContrast);
	}
}

void UsbDemo::SetImageContrast()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_IMAGE_CONTRAST struImageContrast = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struImageContrast.dwContrast = 50; //对比度50
	struConfigInputInfo.lpInBuffer = &struImageContrast;
	struConfigInputInfo.dwInBufferSize = sizeof(struImageContrast);
	if (!USB_GetDeviceConfig(m_lUserID, USB_SET_IMAGE_CONTRAST, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_IMAGE_CONTRAST ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_SET_IMAGE_CONTRAST dwContrast[%d]\r\n", struImageContrast.dwContrast);
	}
}

void UsbDemo::SetSystemUpdateFirmware()
{
	if (m_bUpgrade)
	{
		printf("Device Upgrading......\r\n");
		printf("Press 50 to check Update states...\r\n");
		return;
	}
	if (m_nTimeout < 15 || m_nTimeout > 255)
	{
		printf("Timeout time range should between 15(include) and 255(include)\r\n");
		return;
	}

	USB_UPGRADE_COND struUpgradeCond = { 0 };
	struUpgradeCond.dwSize = sizeof(struUpgradeCond);
	struUpgradeCond.byTimeout = m_nTimeout;
	char szFilePatch[256] = "./USBSDKLog/digicap.dav";
	DWORD dwError = 0;
	m_lUpgradeHandle = USB_Upgrade(m_lUserID, 0, szFilePatch, &struUpgradeCond, sizeof(struUpgradeCond));
	if (-1 == m_lUpgradeHandle)
	{
		dwError = USB_GetLastError();
		printf("FAILED USB_Upgrade ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		m_bUpgrade = TRUE;
		printf("SUCCESS USB_Upgrade() upgrading...\r\n");
		printf("Press 50 to check Update states...\r\n");
	}
	// sleep(2);
	// if (!USB_GetUpgradeState(m_lUpgradeHandle, &m_struUpgradeState))
	// {
	// 	m_bUpgrade = FALSE;
	// 	printf("FAILED USB_SDK_GetUpgradeState\r\n");
	// 	DWORD dwError = USB_GetLastError();
	// 	printf("m_lUpgradeHandle = [%d] byState = [%d], byProgress = [%d]\r\n", m_lUpgradeHandle, m_struUpgradeState.byState, m_struUpgradeState.byProgress);
		
	// 	printf("ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	// }
	// else
	// {
	// 	printf("m_lUpgradeHandle = [%d] byState = [%d], byProgress = [%d]\r\n", m_lUpgradeHandle, m_struUpgradeState.byState, m_struUpgradeState.byProgress);
	// 	switch (m_struUpgradeState.byState)
	// 	{
	// 	case USB_UPGRADE_FAILED:
	// 	{
	// 		printf("Upgrade failed\r\n");
	// 		DWORD dwError = USB_GetLastError();
	// 		printf("ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	// 		m_bUpgrade = FALSE;
	// 		break;
	// 	}
	// 	case USB_UPGRADE_SUCCESS:
	// 	{
	// 		m_bUpgrade = FALSE;
	// 		printf("SUCCESS Upgrade\r\n");
	// 		printf("Before operate this device,please enum and login device again\r\n");
	// 		break;
	// 	}
	// 	case USB_UPGRADE_TRANS:
	// 	{
	// 		printf("Upgrade packet transferring...\r\n");
	// 		//sleep(1);
	// 		break;
	// 	}
	// 	case USB_UPGRADE_FLASH_FAILED:
	// 	{
	// 		m_bUpgrade = FALSE;
	// 		printf("Upgrade write flash failed\r\n");
	// 		DWORD dwError = USB_GetLastError();
	// 		printf("ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	// 		break;
	// 	}
	// 	case USB_UPGRADE_TYPE_UNMATCH:
	// 	{
	// 		m_bUpgrade = FALSE;
	// 		printf("Upgrade type unmatch\r\n");
	// 		DWORD dwError = USB_GetLastError();
	// 		printf("ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	// 		break;
	// 	}
	// 	default:
	// 	{
	// 		m_bUpgrade = FALSE;
	// 		printf("Error Unknown upgrade status\r\n");
	// 		DWORD dwError = USB_GetLastError();
	// 		printf("ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	// 		break;
	// 	}
	// 	}
	// }

	// USB_CloseUpgradeHandle(33);
	// dwError = USB_GetLastError();
	// printf("FAILED USB_Upgrade ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	// USB_CloseUpgradeHandle(m_lUpgradeHandle);
	// dwError = USB_GetLastError();
	// printf("FAILED USB_Upgrade ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
}


void UsbDemo::CloseUpgradeHandle()
{
	if (m_bUpgrade)
	{
		if (!USB_CloseUpgradeHandle(m_lUpgradeHandle))
		{
			printf("FAILED USB_CloseUpgradeHandle, errorcode [%d]\r\n", USB_GetLastError());
		}
		else
		{
			m_bUpgrade = FALSE;	
			sleep(2);
			pthread_join(m_tid, NULL);	
			printf("success USB_CloseUpgradeHandle\r\n");				
		}
	}
    m_lUpgradeHandle = USB_INVALID_UPGRADE_HANDLE;
}

void UsbDemo::GetDeviceUpgradeState()
{
	if (!m_bUpgrade)
	{
		printf("Not upgrading...\r\n");
	}

	//TODO：开启线程关闭升级  //其他功能需判断升级状态
	if (!USB_GetUpgradeState(m_lUpgradeHandle, &m_struUpgradeState))
	{
		m_bUpgrade = FALSE;
		printf("FAILED USB_SDK_GetUpgradeState\r\n");
		DWORD dwError = USB_GetLastError();
		printf("m_lUpgradeHandle = [%d] byState = [%d], byProgress = [%d]\r\n", m_lUpgradeHandle, m_struUpgradeState.byState, m_struUpgradeState.byProgress);
		
		printf("ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("m_lUpgradeHandle = [%d] byState = [%d], byProgress = [%d]\r\n", m_lUpgradeHandle, m_struUpgradeState.byState, m_struUpgradeState.byProgress);
		switch (m_struUpgradeState.byState)
		{
		case USB_UPGRADE_FAILED:
		{
			printf("Upgrade failed\r\n");
			DWORD dwError = USB_GetLastError();
			printf("ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
			m_bUpgrade = FALSE;
			break;
		}
		case USB_UPGRADE_SUCCESS:
		{
			m_bUpgrade = FALSE;
			printf("SUCCESS Upgrade\r\n");
			printf("Before operate this device,please enum and login device again\r\n");
			break;
		}
		case USB_UPGRADE_TRANS:
		{
			printf("Upgrade packet transferring...\r\n");
			//sleep(1);
			break;
		}
		case USB_UPGRADE_FLASH_FAILED:
		{
			m_bUpgrade = FALSE;
			printf("Upgrade write flash failed\r\n");
			DWORD dwError = USB_GetLastError();
			printf("ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
			break;
		}
		case USB_UPGRADE_TYPE_UNMATCH:
		{
			m_bUpgrade = FALSE;
			printf("Upgrade type unmatch\r\n");
			DWORD dwError = USB_GetLastError();
			printf("ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
			break;
		}
		default:
		{
			m_bUpgrade = FALSE;
			printf("Error Unknown upgrade status\r\n");
			DWORD dwError = USB_GetLastError();
			printf("ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
			break;
		}
		}
	}
}

void UsbDemo::SetImageBackgroundCorrect()
{
	USB_COMMON_COND struCond = { 0 };
	USB_CONTROL_INPUT_INFO struControlInputInfo = { 0 };

	struCond.byChannelID = 1;
	struControlInputInfo.lpCondBuffer = &struCond;
	struControlInputInfo.dwCondBufferSize = sizeof(struCond);
	if (!USB_Control(m_lUserID, USB_SET_IMAGE_BACKGROUND_CORRECT, &struControlInputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_IMAGE_BACKGROUND_CORRECT ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_SET_IMAGE_BACKGROUND_CORRECT\r\n");
	}
}

void UsbDemo::GetSystemDiagnoseData()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_SYSTEM_DIAGNOSED_DATA struSysDiagnosedData = { 0 };
	BYTE *pData = new BYTE[BUFFER_LEN];
	if (NULL == pData)
	{
		return;
	}
	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struSysDiagnosedData;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struSysDiagnosedData);

	struSysDiagnosedData.pDiagnosedData = pData;
	struSysDiagnosedData.dwDataLenth = BUFFER_LEN;
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_SYSTEM_DIAGNOSED_DATA, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_SYSTEM_DIAGNOSED_DATA ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		if (struSysDiagnosedData.dwDataLenth > 0)
		{
			FILE *fd = NULL;
			fd = fopen("./USBSDKLog/diagnoseinformation.txt", "w");
			fwrite((void *)struSysDiagnosedData.pDiagnosedData, 1, struSysDiagnosedData.dwDataLenth, fd);
			fclose(fd);
			fd = NULL;
		}
		printf("SUCCESS  USB_GET_SYSTEM_DIAGNOSED_DATA dwDataLenth[%d]\r\n", struSysDiagnosedData.dwDataLenth);
	}
	delete[] pData;
	pData = NULL;
}

void UsbDemo::SetImageManualCorrect()
{
	USB_COMMON_COND struCond = { 0 };
	USB_CONTROL_INPUT_INFO struControlInputInfo = { 0 };

	struCond.byChannelID = 1;
	struControlInputInfo.lpCondBuffer = &struCond;
	struControlInputInfo.dwCondBufferSize = sizeof(struCond);
	if (!USB_Control(m_lUserID, USB_SET_IMAGE_MANUAL_CORRECT, &struControlInputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_IMAGE_MANUAL_CORRECT ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_SET_IMAGE_MANUAL_CORRECT\r\n");

	}
}

void UsbDemo::GetImageEnhance()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_IMAGE_ENHANCEMENT struImageEnhancement = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struImageEnhancement;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struImageEnhancement);
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_IMAGE_ENHANCEMENT, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_IMAGE_ENHANCEMENT ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_IMAGE_ENHANCEMENT byNoiseReduceMode[%d] dwGeneralLevel[%d] dwFrameNoiseReduceLevel[%d] dwInterFrameNoiseReduceLevel[%d] byPaletteMode[%d] byLSEDetailEnabled[%d] dwLSEDetailLevel[%d]\r\n",
			struImageEnhancement.byNoiseReduceMode, struImageEnhancement.dwGeneralLevel, struImageEnhancement.dwFrameNoiseReduceLevel, struImageEnhancement.dwInterFrameNoiseReduceLevel, struImageEnhancement.byPaletteMode, struImageEnhancement.byLSEDetailEnabled, struImageEnhancement.dwLSEDetailLevel);
	}
}

void UsbDemo::SetImageEnhancement()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_IMAGE_ENHANCEMENT struImageEnhancement = { 0 };
	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);


	struImageEnhancement.byNoiseReduceMode = 2; // 专家模式
	struImageEnhancement.dwGeneralLevel = 50;
	struImageEnhancement.dwFrameNoiseReduceLevel = 50;
	struImageEnhancement.dwInterFrameNoiseReduceLevel = 50;
	struImageEnhancement.byPaletteMode = 1;
	struImageEnhancement.byLSEDetailEnabled = 1;
	struImageEnhancement.dwLSEDetailLevel = 50;
	struConfigInputInfo.lpInBuffer = &struImageEnhancement;
	struConfigInputInfo.dwInBufferSize = sizeof(struImageEnhancement);
	if (!USB_SetDeviceConfig(m_lUserID, USB_SET_IMAGE_ENHANCEMENT, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_IMAGE_ENHANCEMENT ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_SET_IMAGE_ENHANCEMENT byNoiseReduceMode[%d] dwGeneralLevel[%d] dwFrameNoiseReduceLevel[%d] dwInterFrameNoiseReduceLevel[%d] byPaletteMode[%d] byLSEDetailEnabled[%d] dwLSEDetailLevel[%d]\r\n",
			struImageEnhancement.byNoiseReduceMode, struImageEnhancement.dwGeneralLevel, struImageEnhancement.dwFrameNoiseReduceLevel, struImageEnhancement.dwInterFrameNoiseReduceLevel, struImageEnhancement.byPaletteMode, struImageEnhancement.byLSEDetailEnabled, struImageEnhancement.dwLSEDetailLevel);
	}
}

void UsbDemo::GetImageVideoAdjust()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_IMAGE_VIDEO_ADJUST struImageVideoAdjuse = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struImageVideoAdjuse;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struImageVideoAdjuse);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_IMAGE_VIDEO_ADJUST, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_IMAGE_VIDEO_ADJUST ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_IMAGE_VIDEO_ADJUST byImageFlipStyle[%d] byPowerLineFrequencyMode[%d] byCorridor[%d]\r\n",
			struImageVideoAdjuse.byImageFlipStyle, struImageVideoAdjuse.byPowerLineFrequencyMode, struImageVideoAdjuse.byCorridor);
	}
}

void UsbDemo::SetImageVideoAdjust()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_IMAGE_VIDEO_ADJUST struImageVideoAdjuse = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struImageVideoAdjuse.byImageFlipStyle = 1;
	struImageVideoAdjuse.byPowerLineFrequencyMode = 1;
	struImageVideoAdjuse.byCorridor = 1;
	struConfigInputInfo.lpInBuffer = &struImageVideoAdjuse;
	struConfigInputInfo.dwInBufferSize = sizeof(struImageVideoAdjuse);
	if (!USB_SetDeviceConfig(m_lUserID, USB_SET_IMAGE_VIDEO_ADJUST, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_IMAGE_VIDEO_ADJUST ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_SET_IMAGE_VIDEO_ADJUST byImageFlipStyle[%d] byPowerLineFrequencyMode[%d] byCorridor[%d]\r\n",
			struImageVideoAdjuse.byImageFlipStyle, struImageVideoAdjuse.byPowerLineFrequencyMode, struImageVideoAdjuse.byCorridor);
	}
}

void UsbDemo::GetThermometryBasicParam()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMOMETRY_BASIC_PARAM struThermometryBasicParam = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struThermometryBasicParam;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struThermometryBasicParam);
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_THERMOMETRY_BASIC_PARAM, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_THERMOMETRY_BASIC_PARAM ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_THERMOMETRY_BASIC_PARAM byImageFlipStyle[%d] byDisplayMaxTemperatureEnabled[%d] byDisplayMinTemperatureEnabled[%d]\r\n",
			struThermometryBasicParam.byEnabled, struThermometryBasicParam.byDisplayMaxTemperatureEnabled, struThermometryBasicParam.byDisplayMinTemperatureEnabled);
	}
}

void UsbDemo::SetThermometryBasicParam()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMOMETRY_BASIC_PARAM struThermometryBasicParam = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struThermometryBasicParam;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struThermometryBasicParam);
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_THERMOMETRY_BASIC_PARAM, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_THERMOMETRY_BASIC_PARAM ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		struConfigInputInfo.lpInBuffer = &struThermometryBasicParam;
		struConfigInputInfo.dwInBufferSize = sizeof(struThermometryBasicParam);
		if (!USB_GetDeviceConfig(m_lUserID, USB_SET_THERMOMETRY_BASIC_PARAM, &struConfigInputInfo, &struConfigOutputInfo))
		{
			DWORD dwError = USB_GetLastError();
			printf("FAILED USB_SET_THERMOMETRY_BASIC_PARAM ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
		}
		else
		{
			printf("SUCCESS  USB_SET_THERMOMETRY_BASIC_PARAM byImageFlipStyle[%d] byDisplayMaxTemperatureEnabled[%d] byDisplayMinTemperatureEnabled[%d]\r\n",
				struThermometryBasicParam.byEnabled, struThermometryBasicParam.byDisplayMaxTemperatureEnabled, struThermometryBasicParam.byDisplayMinTemperatureEnabled);
		}
	}
}

void UsbDemo::GetThermometryMode()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMOMETRY_MODE struThermometryMode = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struThermometryMode;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struThermometryMode);
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_THERMOMETRY_MODE, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_THERMOMETRY_MODE ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_THERMOMETRY_MODE byThermometryMode[%d] byThermometryROIEnabled[%d]\r\n",
			struThermometryMode.byThermometryMode, struThermometryMode.byThermometryROIEnabled);
	}
}

void UsbDemo::SetThermometryMode()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMOMETRY_MODE struThermometryMode = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struThermometryMode.byThermometryMode = 1;//专家
	struThermometryMode.byThermometryROIEnabled = 2;
	struConfigInputInfo.lpInBuffer = &struThermometryMode;
	struConfigInputInfo.dwInBufferSize = sizeof(struThermometryMode);
	if (!USB_SetDeviceConfig(m_lUserID, USB_SET_THERMOMETRY_MODE, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_THERMOMETRY_MODE ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_SET_THERMOMETRY_MODE byThermometryMode[%d] byThermometryROIEnabled[%d]\r\n",
			struThermometryMode.byThermometryMode, struThermometryMode.byThermometryROIEnabled);
	}
}

void UsbDemo::GetThermometryRegions()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMOMETRY_REGIONS struThermometryRegions = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struThermometryRegions;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struThermometryRegions);
	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_THERMOMETRY_REGIONS, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_THERMOMETRY_REGIONS ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_THERMOMETRY_REGIONS byRegionNum[%d]\r\n",
			struThermometryRegions.byRegionNum);
	}
}

void UsbDemo::SetThermometryRegions()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMOMETRY_REGIONS struThermometryRegions = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struThermometryRegions;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struThermometryRegions);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_THERMOMETRY_REGIONS, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_THERMOMETRY_REGIONS ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		struConfigInputInfo.lpInBuffer = &struThermometryRegions;
		struConfigInputInfo.dwInBufferSize = sizeof(struThermometryRegions);

		if (!USB_SetDeviceConfig(m_lUserID, USB_SET_THERMOMETRY_REGIONS, &struConfigInputInfo, &struConfigOutputInfo))
		{
			DWORD dwError = USB_GetLastError();
			printf("FAILED USB_SET_THERMOMETRY_REGIONS ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
		}
		else
		{
			printf("SUCCESS  USB_SET_THERMOMETRY_REGIONS byRegionNum[%d]\r\n",
				struThermometryRegions.byRegionNum);
		}
	}
}

void UsbDemo::GetThermalStreamParam()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMAL_STREAM_PARAM struThermalStreamParam = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struThermalStreamParam;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struThermalStreamParam);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_THERMAL_STREAM_PARAM, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_THERMAL_STREAM_PARAM ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_THERMAL_STREAM_PARAM dwSize[%d] byVideoCodingType[%d]\r\n",
			struThermalStreamParam.dwSize, struThermalStreamParam.byVideoCodingType);
	}
}

void UsbDemo::GetThermalAlgVersion()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMAL_ALG_VERSION struThermalAlgVersion = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struThermalAlgVersion;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struThermalAlgVersion);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_THERMAL_ALG_VERSION, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_THERMAL_ALG_VERSION ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_THERMOMETRY_REGIONS dwSize[%d] byThermometryAlgName[%s]\r\n",
			struThermalAlgVersion.dwSize, struThermalAlgVersion.byThermometryAlgName);
	}
}

void UsbDemo::SetThermalStreamParam()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMAL_STREAM_PARAM struThermalStreamParam = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

    printf(
        "Select:\r\n"
        "\t 0. \r\n"
        "\t 1. \r\n"
        "\t 2. \r\n"
        "\t 3. \r\n"
        "\t 4. \r\n"
        "\t 5. \r\n"
        "\t 6. \r\n"
        "\t 7. \r\n"
        "\t 8. \r\n"
        "\t 9. \r\n"
        );

    int iIn = CheckBoardInput();
    if (-1 == iIn)
    {
        printf("KeyBoard Input Invalid Parameters or Exit...\r\n");
        return;
    }

    struThermalStreamParam.byVideoCodingType = iIn;//全屏测温数据
	struConfigInputInfo.lpInBuffer = &struThermalStreamParam;
	struConfigInputInfo.dwInBufferSize = sizeof(struThermalStreamParam);

	if (!USB_SetDeviceConfig(m_lUserID, USB_SET_THERMAL_STREAM_PARAM, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_THERMAL_STREAM_PARAM ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_SET_THERMAL_STREAM_PARAM dwSize[%d] byVideoCodingType[%d]\r\n",
			struThermalStreamParam.dwSize, struThermalStreamParam.byVideoCodingType);
	}
}

void UsbDemo::GetTemperatureCorrect()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_TEMPERATURE_CORRECT struTemperatureCorrect = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struTemperatureCorrect;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struTemperatureCorrect);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_TEMPERATURE_CORRECT, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_TEMPERATURE_CORRECT ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_TEMPERATURE_CORRECT dwSize[%d] byEnabled[%d]\r\n",
			struTemperatureCorrect.dwSize, struTemperatureCorrect.byEnabled);
	}
}

void UsbDemo::SetTemperatureCorrect()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_TEMPERATURE_CORRECT struTemperatureCorrect = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struTemperatureCorrect;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struTemperatureCorrect);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_TEMPERATURE_CORRECT, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_TEMPERATURE_CORRECT ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		struConfigInputInfo.lpInBuffer = &struTemperatureCorrect;
		struConfigInputInfo.dwInBufferSize = sizeof(struTemperatureCorrect);

		if (!USB_SetDeviceConfig(m_lUserID, USB_SET_TEMPERATURE_CORRECT, &struConfigInputInfo, &struConfigOutputInfo))
		{
			DWORD dwError = USB_GetLastError();
			printf("FAILED USB_SET_TEMPERATURE_CORRECT ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
		}
		else
		{
			printf("SUCCESS  USB_SET_TEMPERATURE_CORRECT dwSize[%d] byEnabled[%d]\r\n",
				struTemperatureCorrect.dwSize, struTemperatureCorrect.byEnabled);
		}
	}
}

void UsbDemo::GetBlackBody()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_BLACK_BODY struBlackBody = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struBlackBody;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struBlackBody);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_BLACK_BODY, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_BLACK_BODY ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_BLACK_BODY dwSize[%d] byEnabled[%d]\r\n",
			struBlackBody.dwSize, struBlackBody.byEnabled);
	}
}

void UsbDemo::SetBlackBody()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_BLACK_BODY struBlackBody = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struBlackBody;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struBlackBody);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_BLACK_BODY, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_BLACK_BODY ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		struConfigInputInfo.lpInBuffer = &struBlackBody;
		struConfigInputInfo.dwInBufferSize = sizeof(struBlackBody);

		if (!USB_SetDeviceConfig(m_lUserID, USB_SET_BLACK_BODY, &struConfigInputInfo, &struConfigOutputInfo))
		{
			DWORD dwError = USB_GetLastError();
			printf("FAILED USB_SET_BLACK_BODY ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
		}
		else
		{
			printf("SUCCESS  USB_SET_BLACK_BODY dwSize[%d] byEnabled[%d]\r\n",
				struBlackBody.dwSize, struBlackBody.byEnabled);
		}
	}
}

void UsbDemo::GetBodytempCompensation()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_BODYTEMP_COMPENSATION struBodytempCompensation = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struBodytempCompensation;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struBodytempCompensation);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_BODYTEMP_COMPENSATION, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_BODYTEMP_COMPENSATION ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_BODYTEMP_COMPENSATION dwSize[%d] byEnabled[%d]\r\n",
			struBodytempCompensation.dwSize, struBodytempCompensation.byEnabled);
	}
}

void UsbDemo::SetBodytempCompensation()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_BODYTEMP_COMPENSATION struBodytempCompensation = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struConfigOutputInfo.lpOutBuffer = &struBodytempCompensation;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struBodytempCompensation);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_BODYTEMP_COMPENSATION, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_BODYTEMP_COMPENSATION ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		struConfigInputInfo.lpInBuffer = &struBodytempCompensation;
		struConfigInputInfo.dwInBufferSize = sizeof(struBodytempCompensation);

		if (!USB_SetDeviceConfig(m_lUserID, USB_SET_BODYTEMP_COMPENSATION, &struConfigInputInfo, &struConfigOutputInfo))
		{
			DWORD dwError = USB_GetLastError();
			printf("FAILED USB_SET_BODYTEMP_COMPENSATION ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
		}
		else
		{
			printf("SUCCESS  USB_SET_BODYTEMP_COMPENSATION dwSize[%d] byEnabled[%d]\r\n",
				struBodytempCompensation.dwSize, struBodytempCompensation.byEnabled);
		}
	}
}

void UsbDemo::GetRoiMaxTemperatureSearch()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_ROI_MAX_TEMPERATURE_SEARCH struRoiMaxTemperatureSearch = { 0 };
	USB_ROI_MAX_TEMPERATURE_SEARCH_RESULT struRoiMaxTemperatureSearchResult = { 0 };

	char *pData = new char[BUFFER_LEN];
	if (NULL == pData)
	{
		return;
	}
	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struRoiMaxTemperatureSearch.byJpegPicEnabled = 1;
	struRoiMaxTemperatureSearch.byMaxTemperatureOverlay = 1;
	struRoiMaxTemperatureSearch.byRegionsOverlay = 1;
	struRoiMaxTemperatureSearch.byROIRegionNum = 2;
	struRoiMaxTemperatureSearch.struThermalROIRegion[0].byROIRegionID = 1;
	struRoiMaxTemperatureSearch.struThermalROIRegion[0].byROIRegionEnabled = 1;
	struRoiMaxTemperatureSearch.struThermalROIRegion[0].dwROIRegionX = 0;
	struRoiMaxTemperatureSearch.struThermalROIRegion[0].dwROIRegionY = 0;
	struRoiMaxTemperatureSearch.struThermalROIRegion[0].dwROIRegionHeight = 50;
	struRoiMaxTemperatureSearch.struThermalROIRegion[0].dwROIRegionWidth = 150;
	struRoiMaxTemperatureSearch.struThermalROIRegion[0].dwDistance = 50;

	struRoiMaxTemperatureSearch.struThermalROIRegion[1].byROIRegionID = 2;
	struRoiMaxTemperatureSearch.struThermalROIRegion[1].byROIRegionEnabled = 1;
	struRoiMaxTemperatureSearch.struThermalROIRegion[1].dwROIRegionX = 70;
	struRoiMaxTemperatureSearch.struThermalROIRegion[1].dwROIRegionY = 110;
	struRoiMaxTemperatureSearch.struThermalROIRegion[1].dwROIRegionHeight = 10;
	struRoiMaxTemperatureSearch.struThermalROIRegion[1].dwROIRegionWidth = 10;
	struRoiMaxTemperatureSearch.struThermalROIRegion[1].dwDistance = 100;

	//查询参数
	struConfigInputInfo.lpInBuffer = &struRoiMaxTemperatureSearch;
	struConfigInputInfo.dwInBufferSize = sizeof(struRoiMaxTemperatureSearch);


	struRoiMaxTemperatureSearchResult.pJpegPic = (BYTE*)pData;
	struRoiMaxTemperatureSearchResult.dwJpegPicLen = BUFFER_LEN;
	//查询结果
	struConfigOutputInfo.lpOutBuffer = &struRoiMaxTemperatureSearchResult;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struRoiMaxTemperatureSearchResult);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_ROI_MAX_TEMPERATURE_SEARCH, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_ROI_MAX_TEMPERATURE_SEARCH ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		if (struRoiMaxTemperatureSearchResult.dwJpegPicLen > 0)
		{
			FILE *fd = NULL;
			fd = fopen("./USBSDKLog/roimax.jpg", "wb");
			fwrite((void *)struRoiMaxTemperatureSearchResult.pJpegPic, 1, struRoiMaxTemperatureSearchResult.dwJpegPicLen, fd);
			fclose(fd);
			fd = NULL;
		}
		printf("SUCCESS  USB_GET_ROI_MAX_TEMPERATURE_SEARCH dwSize[%d] dwJpegPicLen[%d]\r\n",
			struRoiMaxTemperatureSearchResult.dwSize, struRoiMaxTemperatureSearchResult.dwJpegPicLen);
	}
	delete[] pData;
	pData = NULL;
}

void UsbDemo::GetJpegpicWithAppenddata()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_JPEGPIC_WITH_APPENDDATA struJpegpicWithAppendData = { 0 };
	char *pData = new char[BUFFER_LEN];
	if (NULL == pData)
	{
		return;
	}
	char *pData2 = new char[BUFFER_LEN];
	if (NULL == pData2)
	{
		return;
	}
	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struJpegpicWithAppendData.pP2pData = (BYTE*)pData;
	struJpegpicWithAppendData.dwP2pDataLen = BUFFER_LEN;
	struJpegpicWithAppendData.pJpegPic = (BYTE*)pData2;
	struJpegpicWithAppendData.dwJpegPicLen = BUFFER_LEN;
	struConfigOutputInfo.lpOutBuffer = &struJpegpicWithAppendData;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struJpegpicWithAppendData);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_JPEGPIC_WITH_APPENDDATA, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_JPEGPIC_WITH_APPENDDATA ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		if (struJpegpicWithAppendData.dwJpegPicLen > 0)
		{
			FILE *fd = NULL;
			fd = fopen("./USBSDKLog/append.jpg", "wb");
			fwrite((void *)struJpegpicWithAppendData.pJpegPic, 1, struJpegpicWithAppendData.dwJpegPicLen, fd);
			fclose(fd);
			fd = NULL;
		}
		printf("SUCCESS  USB_GET_JPEGPIC_WITH_APPENDDATA dwSize[%d] dwJpegPicLen[%d]\r\n",
			struJpegpicWithAppendData.dwSize, struJpegpicWithAppendData.dwJpegPicLen);
	}
	delete[] pData;
	pData = NULL;
	delete[] pData2;
	pData2 = NULL;
}

void UsbDemo::GetP2PParam()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_P2P_PARAM struP2pParam = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);
	struConfigOutputInfo.lpOutBuffer = &struP2pParam;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struP2pParam);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_P2P_PARAM, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_P2P_PARAM ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_P2P_PARAM dwSize[%d] byJpegPicEnabled[%d]\r\n",
			struP2pParam.dwSize, struP2pParam.byJpegPicEnabled);
	}
}

void UsbDemo::SetP2PParam()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_P2P_PARAM struP2pParam = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struP2pParam.byJpegPicEnabled = 1;
	struConfigInputInfo.lpInBuffer = &struP2pParam;
	struConfigInputInfo.dwInBufferSize = sizeof(struP2pParam);
	if (!USB_SetDeviceConfig(m_lUserID, USB_SET_P2P_PARAM, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_P2P_PARAM ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_SET_P2P_PARAM dwSize[%d] byJpegPicEnabled[%d]\r\n",
			struP2pParam.dwSize, struP2pParam.byJpegPicEnabled);
	}
}

void UsbDemo::PostDoubleLightsCorrect()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_DOUBLE_LIGHTS_CORRECT struDoubleLightsCorrect = { 0 };
	USB_DOUBLE_LIGHTS_CORRECT_RESULT struDoubleLightsCorrectResult = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	//可见光图片
	FILE *fd = NULL;
	int iReadSize = 0;
	BYTE *pData = new BYTE[BUFFER_LEN];
	if (NULL == pData)
	{
		return;
	}
	fd = fopen("./USBSDKLog/1080p.jpg", "rb");
	fseek(fd, 0, SEEK_END);
	iReadSize = ftell(fd);
	fseek(fd, 0, SEEK_SET);
	fread(pData, 1, iReadSize, fd);

	struDoubleLightsCorrect.pVisiblePic = pData;
	struDoubleLightsCorrect.dwVisiblePicLen = iReadSize;

	fclose(fd);
	fd = NULL;
	struDoubleLightsCorrect.byVisiblePicHorizontalScale = 20;
	struDoubleLightsCorrect.byVisiblePicVerticalScale = 118;
	struDoubleLightsCorrect.wHorizontalCalibrationOffset = 1;
	struDoubleLightsCorrect.wVerticalCalibrationOffset = 1;
	struDoubleLightsCorrect.dwVisibleFocusDistance = 4;
	struDoubleLightsCorrect.dwVisiblePixelInterval = 2;
	struDoubleLightsCorrect.dwHorizontalCenterDistance = 50;
	struDoubleLightsCorrect.dwVerticalCenterDistance = 15;
	struDoubleLightsCorrect.dwCalibrationDistance = 100;

	struConfigInputInfo.lpInBuffer = &struDoubleLightsCorrect;
	struConfigInputInfo.dwInBufferSize = sizeof(struDoubleLightsCorrect);

	struConfigOutputInfo.lpOutBuffer = &struDoubleLightsCorrectResult;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struDoubleLightsCorrectResult);
	struDoubleLightsCorrectResult.pJpegPic = pData;
	struDoubleLightsCorrectResult.dwJpegPicLen = BUFFER_LEN;


	if (!USB_GetDeviceConfig(m_lUserID, USB_POST_DOUBLE_LIGHTS_CORRECT, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_POST_DOUBLE_LIGHTS_CORRECT ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		if (struDoubleLightsCorrectResult.dwJpegPicLen > 0)
		{
			FILE *fd = NULL;
			fd = fopen("./USBSDKLog/double.jpg", "wb");
			fwrite((void *)struDoubleLightsCorrectResult.pJpegPic, 1, struDoubleLightsCorrectResult.dwJpegPicLen, fd);
			fclose(fd);
			fd = NULL;
		}
		printf("SUCCESS  USB_POST_DOUBLE_LIGHTS_CORRECT dwSize[%d] dwJpegPicLen[%d]\r\n",
			struDoubleLightsCorrectResult.dwSize, struDoubleLightsCorrectResult.dwJpegPicLen);
	}
	delete[] pData;
	pData = NULL;
}

void UsbDemo::GetDoubleLightsCorrectPointsCtrl()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL struDoubleLightsCorrectPointsCtrl = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);
	struConfigOutputInfo.lpOutBuffer = &struDoubleLightsCorrectPointsCtrl;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struDoubleLightsCorrectPointsCtrl);

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_GET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL dwSize[%d] byDoubleLightsCorrectPointsEnabled[%d]\r\n",
			struDoubleLightsCorrectPointsCtrl.dwSize, struDoubleLightsCorrectPointsCtrl.byDoubleLightsCorrectPointsEnabled);
	}
}

void UsbDemo::SetDoubleLightsCorrectPointCtrl()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL struDoubleLightsCorrectPointsCtrl = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	struDoubleLightsCorrectPointsCtrl.byDoubleLightsCorrectPointsEnabled = 1;
	struConfigInputInfo.lpInBuffer = &struDoubleLightsCorrectPointsCtrl;
	struConfigInputInfo.dwInBufferSize = sizeof(struDoubleLightsCorrectPointsCtrl);

	if (!USB_SetDeviceConfig(m_lUserID, USB_SET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_SET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL dwSize[%d] byDoubleLightsCorrectPointsEnabled[%d]\r\n",
			struDoubleLightsCorrectPointsCtrl.dwSize, struDoubleLightsCorrectPointsCtrl.byDoubleLightsCorrectPointsEnabled);
	}
}

void UsbDemo::GetThermometryCalibrationFile()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMOMETRY_CALIBRATION_FILE struThermometryCalibrationFile = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	//struConfigInputInfo.lpInBuffer = &struThermometryCalibrationFile;
	//struConfigInputInfo.dwInBufferSize = sizeof(struThermometryCalibrationFile);

	struConfigOutputInfo.lpOutBuffer = &struThermometryCalibrationFile;
	struConfigOutputInfo.dwOutBufferSize = sizeof(struThermometryCalibrationFile);
	BYTE *pData = new BYTE[BUFFER_LEN];
	if (NULL == pData)
	{
		return;
	}
	struThermometryCalibrationFile.pCalibrationFile = pData;
	struThermometryCalibrationFile.dwFileLenth = BUFFER_LEN;

	if (!USB_GetDeviceConfig(m_lUserID, USB_GET_THERMOMETRY_CALIBRATION_FILE, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_THERMOMETRY_CALIBRATION_FILE ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		if (struThermometryCalibrationFile.dwFileLenth > 0)
		{
			FILE *fd = NULL;
			fd = fopen("./USBSDKLog/MT_DS-2TM01-3XFTB20200529CACH415127250.dat", "wb");
			fwrite((void *)struThermometryCalibrationFile.pCalibrationFile, 1, struThermometryCalibrationFile.dwFileLenth, fd);
			fclose(fd);
			fd = NULL;
		}
		printf("SUCCESS  USB_GET_THERMOMETRY_CALIBRATION_FILE dwSize[%d] dwFileLenth[%d]\r\n",
			struThermometryCalibrationFile.dwSize, struThermometryCalibrationFile.dwFileLenth);
	}
	delete[] pData;
	pData = NULL;
}

void UsbDemo::SetThermometryCalibrationFile()
{
	USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	USB_COMMON_COND struCond = { 0 };
	USB_THERMOMETRY_CALIBRATION_FILE struThermometryCalibrationFile = { 0 };

	struCond.byChannelID = 1;
	struConfigInputInfo.lpCondBuffer = &struCond;
	struConfigInputInfo.dwCondBufferSize = sizeof(struCond);

	//可见光图片   ?????
	FILE *fd = NULL;
	int iReadSize = 0;
	char *pData = new char[BUFFER_LEN];
	if (NULL == pData)
	{
		return;
	}
	fd = fopen("./USBSDKLog/MT_DS-2TM01-3XFTB20200529CACH415127250.dat", "rb");
	fseek(fd, 0, SEEK_END);
	iReadSize = ftell(fd);
	fseek(fd, 0, SEEK_SET);
	fread(pData, 1, iReadSize, fd);
	fclose(fd);
	fd = NULL;
	struThermometryCalibrationFile.pCalibrationFile = (BYTE*)pData;
	struThermometryCalibrationFile.dwFileLenth = iReadSize;
	sprintf((char *)struThermometryCalibrationFile.byFileName, "MT_DS-2TM01-3XFTB20200529CACH415127250.dat");
	struConfigInputInfo.lpInBuffer = &struThermometryCalibrationFile;
	struConfigInputInfo.dwInBufferSize = sizeof(struThermometryCalibrationFile);

	//struConfigOutputInfo.lpOutBuffer = &struThermometryCalibrationFile;
	//struConfigOutputInfo.dwOutBufferSize = sizeof(struThermometryCalibrationFile);

	if (!USB_GetDeviceConfig(m_lUserID, USB_SET_THERMOMETRY_CALIBRATION_FILE, &struConfigInputInfo, &struConfigOutputInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_THERMOMETRY_CALIBRATION_FILE ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS  USB_SET_THERMOMETRY_CALIBRATION_FILE dwSize[%d] dwFileLenth[%d]\r\n",
			struThermometryCalibrationFile.dwSize, struThermometryCalibrationFile.dwFileLenth);
	}
	delete[] pData;
	pData = NULL;
}

const int UsbDemo::CheckBoardInput()
{
	int iInput = -1;
	char ch = ' ';
	if (scanf("%d", &iInput) != EOF)
	{
		while ((ch = getchar()) != '\n' && ch != EOF)
		{
			if ('q' == ch)
			{
				return -1;
			}
		}
	}
	return iInput;
}

// void UsbDemo::UsbPreview()  //启动预览
// {
// 	int nPreviewType = USB_STREAM_PS_MJPEG;
// 	printf("Please Select Preview Type\r\n"
// 			"1.USB_STREAM_PS_MJPEG\r\n");
// 	int nPreviewTypeIndex = CheckBoardInput();
// 	if (KEYBOARD_INPUT_FAILED == nPreviewTypeIndex)
// 	{
// 		printf("Input Failed or Unsuppoerted\r\n");
// 		return;
// 	}
// 	if (1 == nPreviewTypeIndex)
// 	{
// 		nPreviewType = USB_STREAM_PS_MJPEG;
// 	}
// 	USB_PREVIEW_PARAM struPreviewParam = {0};
// 	struPreviewParam.dwStreamType = nPreviewType;
// 	//struPreviewParam.bUseAudio = FALSE;
// 	//struPreviewParam.bUseFD = FALSE;
// 	struPreviewParam.dwSize = sizeof(USB_PREVIEW_PARAM);
// 	int iPreviewChannel = USB_StartPreview(m_lUserID, &struPreviewParam);
// 	if (iPreviewChannel < 0)
// 	{

// 		printf("Preview Device Failed, errorcode [%d]\r\n", USB_GetLastError());
// 		return;
// 	}
// 	printf("USB_StartPreview\r\n");
// }

void UsbDemo::UsbStopStreamCallback()
{
    if (USB_StopChannel(m_lUserID, m_iCallBackChannel))
    {
        printf("USB_StopChannel succ\r\n");
    }
    else
    {
        printf("USB_StopChannel fail\r\n");
    }
}

//thiscall
void UsbDemo::UsbStartStreamCallback()
{
    //启动码流回调
	// printf("Please Select Stream Callback Type\r\n"
	// 	"0.USB_STREAM_PS_H264\r\n"
	// 	"1.USB_STREAM_PS_MJPEG\r\n"
	// 	"2.USB_STREAM_H264\r\n"
	// 	"3.USB_STREAM_YUV\r\n");
 //    int nCallBackStreamType = USB_STREAM_MJPEG;

	// int nCallBackTypeIndex = CheckBoardInput();
	// //printf("nCallBackTypeIndex[%d]\r\n", nCallBackTypeIndex);
	// if (KEYBOARD_INPUT_FAILED == nCallBackTypeIndex)
	// {
	// 	printf("KeyBoard input failed\r\n");
	// 	return;
	// }
	// BOOL bInvalid = FALSE;
	// do
	// {
	// 	bInvalid = FALSE;
	//     switch (nCallBackTypeIndex)
	//     {
	//     case 0:
	//         nCallBackStreamType = USB_STREAM_PS_H264;
	//         break;
	//     case 1:
	//         nCallBackStreamType = USB_STREAM_PS_MJPEG;
	//         break;
	//     case 2:
	//         nCallBackStreamType = USB_STREAM_H264;
	//         break;
	//     case 3:
	//         nCallBackStreamType = USB_STREAM_YUV;
	//         break;
	//     default:
	//     	bInvalid = TRUE;
	//     	printf("Unsupported video type ...\r\n");
	//         break;
	//     }
	// }while(bInvalid);

    USB_CONFIG_INPUT_INFO struConfigInputInfo2 = { 0 };
    USB_CONFIG_OUTPUT_INFO struConfigOutputInfo2 = { 0 };
    USB_VIDEO_PARAM struVideoParam = { 0 };
    // struConfigOutputInfo2.lpOutBuffer = &struVideoParam;
    // struConfigOutputInfo2.dwOutBufferSize = sizeof(struVideoParam);
    // if (USB_GetDeviceConfig(m_lUserID, USB_GET_VIDEO_PARAM, &struConfigInputInfo2, &struConfigOutputInfo2))
    // {
    //     printf("SUCCESS USB_GetDeviceConfig()  USB_GET_VIDEO_PARAM\r\n");
    // }
    // else
    // {
    //     printf("failed USB_GetDeviceConfig() USB_GET_VIDEO_PARAM err[%d]\r\n", USB_GetLastError());
    //     USB_Logout(m_lUserID);
    //     USB_Cleanup();
    //     sleep(1);
    //     return;
    // }

    printf(
        "Select:\r\n"
        "\t 0.120*160\r\n"
        "\t 1.240*320\r\n"
        "\t 2.256*192\r\n"
        "\t 3.256*196\r\n"
        "\t 4.256*392\r\n"
        "\t 5.320*240\r\n"
        "\t 6.640*480\r\n"
        "\t 7.1280*720\r\n"
        "\t 8.1920*1080\r\n"
        );

    int iIn = CheckBoardInput();
    if (-1 == iIn)
    {
        printf("KeyBoard Input Invalid Parameters or Exit...\r\n");
        return;
    }
    switch (iIn)
    {
    case 0:
        struVideoParam.dwWidth = 120;   //热成像参数配置
        struVideoParam.dwHeight = 160;
        break;
    case 1:
        struVideoParam.dwWidth = 240;   //热成像参数配置
        struVideoParam.dwHeight = 320;
        break;
    case 2:
        struVideoParam.dwWidth = 256;   //热成像参数配置
        struVideoParam.dwHeight = 192;
        break;
    case 3:
        struVideoParam.dwWidth = 256;   //热成像参数配置
        struVideoParam.dwHeight = 196;
        break;
    case 4:
        struVideoParam.dwWidth = 256;   //热成像参数配置
        struVideoParam.dwHeight = 392;
        break;
    case 5:
        struVideoParam.dwWidth = 320;   //前端参数配置
        struVideoParam.dwHeight = 240;
        break;
    case 6:
        struVideoParam.dwWidth = 640;   //前端参数配置
        struVideoParam.dwHeight = 480;
        break;
    case 7:
        struVideoParam.dwWidth = 1280;   //前端参数配置
        struVideoParam.dwHeight = 720;
        break;
    case 8:
        struVideoParam.dwWidth = 1920;   //前端参数配置
        struVideoParam.dwHeight = 1080;
        break;
    }

    printf(
        "Select:\r\n"
        "\t 0. 5\r\n"
        "\t 1. 10\r\n"
        "\t 2. 15\r\n"
        "\t 3. 20\r\n"
        "\t 4. 25\r\n"
        "\t 5. 30\r\n"
        );

    iIn = CheckBoardInput();
    if (-1 == iIn)
    {
        printf("KeyBoard Input Invalid Parameters or Exit...\r\n");
        return;
    }
    switch (iIn)
    {
    case 0:
        struVideoParam.dwFramerate = 5;
        break;
    case 1:
        struVideoParam.dwFramerate = 10;
        break;
    case 2:
        struVideoParam.dwFramerate = 15;
        break;
    case 3:
        struVideoParam.dwFramerate = 20;
        break;
    case 4:
        struVideoParam.dwFramerate = 25;
        break;
    case 5:
        struVideoParam.dwFramerate = 30;
        break;
    }

    printf(
        "Select:\r\n"
        "\t 0. MJPEG\r\n"
        "\t 1. H264\r\n"
        "\t 2. YUY2\r\n"
        "\t 3. NV12\r\n"
        );

    iIn = CheckBoardInput();
    if (-1 == iIn)
    {
        printf("KeyBoard Input Invalid Parameters or Exit...\r\n");
        return;
    }
    switch (iIn)
    {
    case 0:
        struVideoParam.dwVideoFormat = USB_STREAM_MJPEG;
        break;
    case 1:
        struVideoParam.dwVideoFormat = USB_STREAM_H264;
        break;
    case 2:
        struVideoParam.dwVideoFormat = USB_STREAM_YUY2;
        break;
    case 3:
        struVideoParam.dwVideoFormat = USB_STREAM_NV12;
        break;
    }


    memset(&struConfigInputInfo2, 0, sizeof(struConfigInputInfo2));
    memset(&struConfigOutputInfo2, 0, sizeof(struConfigOutputInfo2));
    struConfigInputInfo2.lpInBuffer = &struVideoParam;
    struConfigInputInfo2.dwInBufferSize = sizeof(struVideoParam);
    printf("StreamCallback m_lUserID [%d]", m_lUserID);
    if (USB_SetDeviceConfig(m_lUserID, USB_SET_VIDEO_PARAM, &struConfigInputInfo2, &struConfigOutputInfo2))
    {
        printf("SUCCESS USB_SetDeviceConfig()  USB_SET_VIDEO_PARAM\r\n");
    }
    else
    {
        printf("failed USB_SetDeviceConfig() USB_SET_VIDEO_PARAM err[%d]\r\n", USB_GetLastError());
        USB_Logout(m_lUserID);
        USB_Cleanup();
        sleep(1);
        return;
    }

    //启动码流回调
    USB_STREAM_CALLBACK_PARAM struDecCbInfo = { 0 };
    switch (iIn)
    {
    case 0:
        struDecCbInfo.dwStreamType = USB_STREAM_MJPEG;
        break;
    case 1:
        struDecCbInfo.dwStreamType = USB_STREAM_H264;
        break;
    case 2:
        struDecCbInfo.dwStreamType = USB_STREAM_YUY2;
        break;
    case 3:
        struDecCbInfo.dwStreamType = USB_STREAM_NV12;
        break;
    }

    struDecCbInfo.pUser = this;
    struDecCbInfo.funcStreamCallBack = fnStreamCallBack(DeviceCallBack);
    struDecCbInfo.dwSize = sizeof(struDecCbInfo);
    m_iCallBackChannel = USB_StartStreamCallback(m_lUserID, &struDecCbInfo);
    printf("m_iCallBackChannel1[%d].\r\n", m_iCallBackChannel);
    // m_iCallBackChannel = USB_StartStreamCallback(m_lUserID, &struDecCbInfo);
    // printf("m_iCallBackChannel2[%d].\r\n", m_iCallBackChannel);


    //printf("iCallBackChannel[%d]\r\n", iCallBackChannel);
    if (m_iCallBackChannel < 0)
    {
    	printf("Set Device Stream Callback Parameters Failed, errorcode [%d]\r\n", USB_GetLastError());
    	return;
    }
    printf("USB_StartStreamCallback()\r\n");

    printf(
        "Select:\r\n"
        "\t 0. 10s\r\n"
        "\t 1. 60s\r\n"
        "\t 2. 600s\r\n"
        "\t 3. 6000s\r\n"
        );

    iIn = CheckBoardInput();
    if (-1 == iIn)
    {
        printf("KeyBoard Input Invalid Parameters or Exit...\r\n");
        return;
    }
    switch (iIn)
    {
    case 0:
        //取流10秒
        sleep(10);
        break;
    case 1:
        //取流10秒
        sleep(60);
        break;
    case 2:
        //取流10秒
        sleep(600);
        break;
    case 3:
        //取流10秒
        sleep(6000);
        break;
    }


    if (!USB_StopChannel(m_lUserID, m_iCallBackChannel))
    {
        printf("USB_StopChannel Failed, errorcode [%d]\r\n", USB_GetLastError());
    }
}

// typedef void(__stdcall *fnStreamCallBack)(LONG handle, USB_FRAME_INFO *pFrameInfo, void* pUser);
void __stdcall UsbDemo::DeviceCallBack(LONG handle, USB_FRAME_INFO *pFrameInfo, void* pUser)
{
	UsbDemo *pThis = (UsbDemo*)pUser;
	if (pThis != NULL)
	{
		printf("Start Stream Callback\r\n");
		pThis->DeviceCallBackLocal(handle, pFrameInfo, pUser);
	}
	//return;
}

void UsbDemo::DeviceCallBackLocal(LONG handle, USB_FRAME_INFO *pFrameInfo, void* pUser)
{
	//char strPrint[512] = { 0 };
    printf("DeviceCallBackLocal:handle[%d], StreamType[%d], FrameLen[%d], RealFrameRate[%d]\n",
        handle, pFrameInfo->dwStreamType, pFrameInfo->dwBufSize, pFrameInfo->dwFrameRate);

	// sprintf(strPrint, "DecCallBack:handle[%d], StreamType[%d], FrameLen[%d], RealFrameRate[%d]\n",
	// 	handle, pFrameInfo->dwStreamType, pFrameInfo->dwBufSize, pFrameInfo->dwFrameRate);
	if (fd == NULL)
	{
		fd = fopen("./USBSDKLog/ThermalStreamCallBack.ps", "wb+");
	}

	fwrite(pFrameInfo->pBuf, 1, pFrameInfo->dwBufSize, fd);
	//fclose(fd);
	//fd = NULL;	
}

void UsbDemo::DeviceLogout()
{
	if (!USB_Logout(m_lUserID))
    {
        DWORD dwError = USB_GetLastError();
        printf("FAILED USB_Logout() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
    }
    else
    {
    	printf("SUCCESS USB_Logout()\r\n[%d]", m_lUserID);
    }
}

//###################################
void UsbDemo::GetCamVideoCap()
{
    USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
	USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };

	if (USB_INVALID_USERID == m_lUserID)
	{
		printf("Please Login Device.\r\n");
		return;
	}
	memset(&m_CamVideoCap, 0, sizeof(m_CamVideoCap));
    struConfigOutputInfo.lpOutBuffer = m_CamVideoCap;
    struConfigOutputInfo.dwOutBufferSize = sizeof(m_CamVideoCap);
	m_nVideoCapCount = 0;
	//获取设备支持的视频格式
    if (!USB_GetDeviceConfig(m_lUserID, USB_GET_VIDEO_CAP, &struConfigInputInfo, &struConfigOutputInfo))
	{
        DWORD dwError = USB_GetLastError();
        printf("FAILED USB_GET_VIDEO_CAP, ErrorCode[%d] ErrorMsg[%s]", dwError, USB_GetErrorMsg(dwError));
        return;
	}
	printf("SUCCESS USB_GET_VIDEO_CAP\r\n");
	//设备支持的视频格式的个数
	for (int i = 0; m_CamVideoCap[i].lListSize != 0; i++)
	{
		m_nVideoCapCount++;
	}
	printf("m_nVideoCapCount [%d]\r\n", m_nVideoCapCount);
}

void UsbDemo::GetCamAudioCap()
{
    USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
    USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
	if (USB_INVALID_USERID == m_lUserID)
	{
		printf("Please Login Device.\r\n");
		return;
	}
	
	memset(&m_CamAudioCap, 0, sizeof(m_CamAudioCap));
    struConfigOutputInfo.lpOutBuffer = m_CamAudioCap;
    struConfigOutputInfo.dwOutBufferSize = sizeof(m_CamAudioCap);
	//获取设备支持的音频格式
	printf("m_lUserID = [%d]\r\n", m_lUserID);

    if (!USB_GetDeviceConfig(m_lUserID, USB_GET_AUDIO_CAP, &struConfigInputInfo, &struConfigOutputInfo))
	{
        DWORD dwError = USB_GetLastError();
        printf("FAILED USB_GET_AUDIO_CAP, ErrorCode[%d] ErrorMsg[%s]\r\n", dwError, USB_GetErrorMsg(dwError));
        return;
	}
	printf("SUCCESS USB_GET_AUDIO_CAP\r\n");

	//设备支持的音频格式的个数
	m_nAudioCapCount = 0;
    for (int i = 0; (m_CamAudioCap[i].nAvgBytesPerSec && m_CamAudioCap[i].nChannels); i++)
    {
        m_nAudioCapCount++;
    }
	printf("m_nAudioCapCount [%d]\r\n", m_nAudioCapCount);	
}


void UsbDemo::UsbGetVideoParam()
{
	if (USB_INVALID_USERID == m_lUserID)
	{
		printf("Please Login Device.\r\n");
		return;
	}	 
    USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
    USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };       
	USB_VIDEO_PARAM struVideoParam = { 0 };
    struConfigOutputInfo.lpOutBuffer = &struVideoParam;
    struConfigOutputInfo.dwOutBufferSize = sizeof(struVideoParam);
    //获取设备视频参数
	printf("m_lUserID = [%d]\r\n", m_lUserID);

    if (!USB_GetDeviceConfig(m_lUserID, USB_GET_VIDEO_PARAM, &struConfigInputInfo, &struConfigOutputInfo))
    {
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_GET_VIDEO_PARAM ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
        return;
    }
    printf("SUCCESS USB_GET_VIDEO_PARAM \r\n");
    printf("dwVideoFormat[%d] dwWidth[%d] dwHeight[%d] dwFramerate[%d]\r\n", 
    	struVideoParam.dwVideoFormat, struVideoParam.dwWidth, struVideoParam.dwHeight, struVideoParam.dwFramerate);
}

void UsbDemo::UsbSetVideoParam()
{
	if (USB_INVALID_USERID == m_lUserID)
	{
		printf("Please Login Device.\r\n");
		return;
	}	
    //更新需要设置的参数
	        //参数配置
    USB_CONFIG_INPUT_INFO struConfigInputInfo1 = { 0 };
    USB_CONFIG_OUTPUT_INFO struConfigOutputInfo1 = { 0 };
    memset(&struConfigInputInfo1, 0, sizeof(struConfigInputInfo1));
    memset(&struConfigOutputInfo1, 0, sizeof(struConfigOutputInfo1));
    USB_VIDEO_CAPACITY m_CamVideo1Cap[100];
    memset(&m_CamVideo1Cap, 0, sizeof(m_CamVideo1Cap));
    struConfigOutputInfo1.lpOutBuffer = &m_CamVideo1Cap;
    struConfigOutputInfo1.dwOutBufferSize = sizeof(m_CamVideo1Cap);
    if (USB_GetDeviceConfig(m_lUserID, USB_GET_VIDEO_CAP, &struConfigInputInfo1, &struConfigOutputInfo1))
    {
        printf("SUCCESS USB_GetDeviceConfig()  USB_GET_VIDEO_CAP\r\n");
    }
    else
    {
        printf("failed USB_GetDeviceConfig() USB_GET_VIDEO_CAP err[%d]\r\n", USB_GetLastError());
        USB_Logout(m_lUserID);
        USB_Cleanup();
        sleep(1);
        return;
    }
    USB_CONFIG_INPUT_INFO struConfigInputInfo2 = { 0 };
    USB_CONFIG_OUTPUT_INFO struConfigOutputInfo2 = { 0 };
    USB_VIDEO_PARAM struVideoParam = { 0 };
    struVideoParam.dwFramerate = m_CamVideo1Cap[0].lFrameRates[0];
    struVideoParam.dwWidth = m_CamVideo1Cap[0].dwWidth;
    struVideoParam.dwHeight = m_CamVideo1Cap[0].dwHeight;
    struVideoParam.dwParamType = m_CamVideo1Cap[0].nType;
    struVideoParam.dwVideoFormat = 101;
    struConfigInputInfo2.lpInBuffer = &struVideoParam;
    struConfigInputInfo2.dwInBufferSize = sizeof(struVideoParam);
    if (USB_SetDeviceConfig(m_lUserID, USB_SET_VIDEO_PARAM, &struConfigInputInfo2, &struConfigOutputInfo2))
    {
        printf("SUCCESS USB_SetDeviceConfig()  USB_SET_VIDEO_PARAM\r\n");
    }
    else
    {
        printf("failed USB_SetDeviceConfig() USB_SET_VIDEO_PARAM err[%d]\r\n", USB_GetLastError());
        USB_Logout(m_lUserID);
        USB_Cleanup();
        sleep(1);
        return;
    }
    printf("SUCCESS USB_SET_VIDEO_PARAM\r\n");
    printf("dwVideoFormat[%d] dwWidth[%d] dwHeight[%d] dwFramerate[%d]\r\n", 
	struVideoParam.dwVideoFormat, struVideoParam.dwWidth, struVideoParam.dwHeight, struVideoParam.dwFramerate);
}

void UsbDemo::UsbSetSrcStreamType()
{
	if (USB_INVALID_USERID == m_lUserID)
	{
		printf("Please Login Device.\r\n");
		return;
	}
	char ch = ' ';
	printf("PbPreviewAudio || bCaptureAudio, y or n?\r\n");
	while ((ch = getchar()) != 'y' && ch != 'Y' && ch != 'n' && ch != 'N')
	{
		printf("Please Input a Valid Value, y or n?.\r\n");
	}
	if ('y' == ch || 'Y' == ch)
	{
		m_bPreviewAudio = TRUE;
		m_bCaptureAudio = TRUE;
	}
	else
	{
		m_bPreviewAudio = FALSE;
		m_bCaptureAudio = FALSE;
	}
    //更新需要设置的参数
	//int dwSrcStreamType = m_CamVideoCap[0].nType;   //固定值
    
    USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
    USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
    USB_SRC_STREAM_CFG struSrcStreamCfg = { 0 };
    struSrcStreamCfg.dwStreamType = USB_STREAM_MJPEG; //固定值 USB_STREAM_MJPEG
    struSrcStreamCfg.bUseAudio = (m_bPreviewAudio || m_bCaptureAudio);

    memset(&struConfigInputInfo, 0, sizeof(struConfigInputInfo));
    memset(&struConfigOutputInfo, 0, sizeof(struConfigOutputInfo));

    struConfigInputInfo.lpInBuffer = &struSrcStreamCfg;
    struConfigInputInfo.dwInBufferSize = sizeof(struSrcStreamCfg);

    //设置设备视频参数
   	printf("m_lUserID = [%d]\r\n", m_lUserID);
  
    if (!USB_SetDeviceConfig(m_lUserID, USB_SET_SRC_STREAM_TYPE, &struConfigInputInfo, &struConfigOutputInfo))
    {
		m_bPreviewAudio = FALSE;
		m_bCaptureAudio = FALSE;
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_SRC_STREAM_TYPE ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
        return;
    }
    printf("SUCCESS USB_SET_SRC_STREAM_TYPE\r\n");
    printf("dwStreamType[%d] bUseAudio[%s]\r\n", struSrcStreamCfg.dwStreamType, struSrcStreamCfg.bUseAudio);
}

void UsbDemo::UsbSetAudioParam()
{
	if (!m_bPreviewAudio && !m_bCaptureAudio)
	{
		printf("Please Open Audio Stream.\r\n");
		return;
	}
	if (USB_INVALID_USERID == m_lUserID)
	{
		printf("Please Login Device.\r\n");
		return;
	}	

    USB_AUDIO_PARAM struWF = { 0 };
    USB_CONFIG_INPUT_INFO struConfigInputInfo = { 0 };
    USB_CONFIG_OUTPUT_INFO struConfigOutputInfo = { 0 };
    //选择音频格式
    //GetAudioFormat(1, &struWF); 
    struWF = m_CamAudioCap[0];   //选择音频能力，固定值
    memcpy(&struWF, &m_CamAudioCap[0], sizeof(m_CamAudioCap[0]));   //固定值
    memset(&struConfigInputInfo, 0, sizeof(struConfigInputInfo));
    memset(&struConfigOutputInfo, 0, sizeof(struConfigOutputInfo));

    struConfigInputInfo.lpInBuffer = &struWF;
    struConfigInputInfo.dwInBufferSize = sizeof(struWF);

	printf("m_lUserID = [%d]\r\n", m_lUserID);

    if (!USB_SetDeviceConfig(m_lUserID, USB_SET_AUDIO_PARAM, &struConfigInputInfo, &struConfigOutputInfo))
    {
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_SET_AUDIO_PARAM ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
        return;
    }
    printf("SUCCESS USB_SET_AUDIO_PARAM\r\nPreviewAudio or CaptureAudio\r\n");
}

// void CameraUsbDemo::UsbStreamCallBack()
// {
// 	printf(
// 		"Please Select:\r\n"
// 		"\t 0.USB_STREAM_PS_H264.\r\n"
// 		"\t 1.USB_STREAM_PS_MJPEG.\r\n"
// 		"\t 2.USB_STREAM_H264.\r\n"
// 		"\t 3.USB_STREAM_YUV.\r\n"

// 		"\r Press q to exit.\r\n");
// 	int iCallBackStreamIndex =  CheckBoardInput();

//     int nCallBackStreamType = USB_STREAM_PS_H264;
// 	if (CUSTOM_INVALID_VALUE == iCallBackStreamIndex)
// 	{
// 		return;
// 	}
// 	BOOL bInvalid = FALSE;
// 	do{
// 		bInvalid = FALSE;
// 	    switch (iCallBackStreamIndex)
// 	    {
// 		    case 0:
// 		    {
// 		        nCallBackStreamType = USB_STREAM_PS_H264;
// 		        break;
// 		    }
// 		    case 1:
// 		    {
// 		        nCallBackStreamType = USB_STREAM_PS_MJPEG;
// 		        break;
// 		    }
// 		    case 2:
// 		    {
// 		        nCallBackStreamType = USB_STREAM_H264;
// 		        break;
// 		    }
// 		    case 3:
// 		    {
// 		        nCallBackStreamType = USB_STREAM_YUV;
// 		        break;
// 		    }
// 		    default:
// 			{	
// 				bInvalid = TRUE;
// 				printf("Unsupported Stream Type.\r\nPlease Input Again.\r\n");
// 		        break;
// 			}
// 		}
// 	}while(bInvalid);

//     //启动码流回调
//     USB_STREAM_CALLBACK_PARAM struDecCbInfo = { 0 };
//     struDecCbInfo.dwStreamType = nCallBackStreamType;
//     struDecCbInfo.pUser = &struDecCbInfo;
//     struDecCbInfo.funcStreamCallBack = fnStreamCallBack(&CameraUsbDemo::DecCallBack);
//     struDecCbInfo.dwSize = sizeof(struDecCbInfo);
// 	printf("m_lUserID = [%d]\r\n", m_lUserID);
//     m_iCallBackChannel = USB_StartStreamCallback(m_lUserID, &struDecCbInfo);
//     printf("m_iCallBackChannel [%d]\r\n", m_iCallBackChannel);
//     if (m_iCallBackChannel < 0)
//     {
// 		DWORD dwError = USB_GetLastError();
// 		printf("FAILED USB_StartStreamCallback() ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
//         return;
//     }
// 	if (m_iCallBackChannel >= 0)
// 	{
// 	    m_bRunning = TRUE;
// 	    printf("SUCCESS USB_StartStreamCallback() ErrorCode = [%d]\r\n", USB_GetLastError());
// 	}

// }


