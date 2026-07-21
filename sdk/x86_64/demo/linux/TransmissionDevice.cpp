#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "TransmissionDevice.h"

using namespace std;

TransmissionDevice::TransmissionDevice()
{
	m_bResource = TRUE;
}


void TransmissionDevice::Usage(void)
{
	printf("Select Transmission Capacity:\r\n");
	PRINTF(CUSTOM_PRINT_MENU);
	PRINTF(CUSTOM_GET_SDK_VERSION);
	PRINTF(CUSTOM_USB_INIT);
	PRINTF(CUSTOM_SET_LOGTOFILE);
	PRINTF(CUSTOM_GET_DEVICE_COUNT);
	PRINTF(CUSTOM_ENUM_DEVICE);
	PRINTF(CUSTOM_LOGIN_DEVICE);
	PRINTF(CUSTOM_DEVICE_LOGOUT);
	PRINTF(CUSTOM_CLEANUP);
	PRINTF(TRANSMISSION_UPLOAD);
	PRINTF(TRANSMISSION_DOWNLOAD);
	printf("\t Press q to quit...\r\n");
}

void TransmissionDevice::UsbImplement()
{
	while (!m_bExit)
	{
		int iIn = CheckBoardInput();
		DoBusiness(iIn);
    }
}

void TransmissionDevice::DoBusiness(int iType)
{
	switch (iType)
	{
		case KEYBOARD_INPUT_FAILED:
		{
			printf("Acs Device Exit...\r\n");
			m_bExit = TRUE;
			return;
		}
		case CUSTOM_PRINT_MENU:
		{
			Usage();
			break;
		}
		case CUSTOM_GET_SDK_VERSION: //打印SDK版本号
		{
			FuncGetSdkVersion();
			break;
		}
		case CUSTOM_USB_INIT: //SDK初始化
		{
			FuncSdkInit();
			break;
		}
		case CUSTOM_SET_LOGTOFILE: //开启SDK日志
		{
			SetLogFile();
			break;
		}
		case CUSTOM_GET_DEVICE_COUNT: //获取设备数量
		{
			FuncGetDeviceCount();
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
		case CUSTOM_DEVICE_LOGOUT:
		{
			DeviceLogout();
			break;
		}
		case CUSTOM_CLEANUP: //反初始化
		{	
			FuncSdkCleanup();
			break;
		}
		case TRANSMISSION_UPLOAD:
		{
			UploadFile();
			break;
		}
		case TRANSMISSION_DOWNLOAD:
		{
			DownloadFile();
			break;
		}
		default:
		{
			printf("FAILED Unsupported\r\n");
			break;
		}
	}
}

void TransmissionDevice::UploadFile()
{
	USB_FILE_TRANSFER_INFO struFileTransferInfo = { 0 };
	struFileTransferInfo.dwSize = sizeof(struFileTransferInfo);
	memcpy(struFileTransferInfo.byLocalFileName, "./upload/123.txt", sizeof("./upload/123.txt"));
	memcpy(struFileTransferInfo.byRemoteFileName, "/data/test.txt", sizeof("/data/test.txt"));
    USB_FILE_TRANSFER_PROGRESS_INFO struProgressInfo = { 0 };
	struProgressInfo.dwSize = sizeof(struProgressInfo);

	if (!USB_FileTransfer_V20(m_lUserID, USB_TRANS_FILE_UPLOAD_START, &struFileTransferInfo, &struProgressInfo))
    {
        DWORD dwError = USB_GetLastError();
		printf("FAILED USB_FileTransfer_V20 USB_TRANS_FILE_UPLOAD_START ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
		return;
    }
	else
	{
		printf("SUCCESS USB_FileTransfer_V20 USB_TRANS_FILE_UPLOAD_START\r\n");
	}

	while (true)
	{
		if (!USB_FileTransfer_V20(m_lUserID, USB_TRANS_FILE_UPLOAD_PROGRESS, &struFileTransferInfo, &struProgressInfo))
		{
			DWORD dwError = USB_GetLastError();
			printf("FAILED USB_FileTransfer_V20 USB_TRANS_FILE_UPLOAD_PROGRESS ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
			break;
		}

		//状态判断
		if (struProgressInfo.byState == USB_FILE_TRANSFER_FAIL)
		{
			printf("USB_FileTransfer_V20 USB_TRANS_FILE_UPLOAD_PROGRESS byState = [%d]\r\n", struProgressInfo.byState);
			break;
		}

		//传输中，打印进度
		printf("USB_TRANS_FILE_UPLOAD_PROGRESS [%d]\r\n", struProgressInfo.byProgress);
		sleep(1);

		//完成判断
		if (struProgressInfo.byState == USB_FILE_TRANSFER_SUCC || struProgressInfo.byProgress == 100)
		{
			break;
		}
	}

	//关闭上传
	if (!USB_FileTransfer_V20(m_lUserID, USB_TRANS_FILE_UPLOAD_STOP, &struFileTransferInfo, &struProgressInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_FileTransfer_V20 USB_TRANS_FILE_UPLOAD_STOP ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_FileTransfer_V20 USB_TRANS_FILE_UPLOAD_STOP\r\n");
	}
}

void TransmissionDevice::DownloadFile()
{
	USB_FILE_TRANSFER_INFO struFileTransferInfo = { 0 };
	struFileTransferInfo.dwSize = sizeof(struFileTransferInfo);
	memcpy(struFileTransferInfo.byLocalFileName, "./download/123.txt", sizeof("./download/123.txt"));
	memcpy(struFileTransferInfo.byRemoteFileName, "/data/test.txt", sizeof("/data/test.txt"));
    USB_FILE_TRANSFER_PROGRESS_INFO struProgressInfo = { 0 };
	struProgressInfo.dwSize = sizeof(struProgressInfo);

	if (!USB_FileTransfer_V20(m_lUserID, USB_TRANS_FILE_DOWNLOAD_START, &struFileTransferInfo, &struProgressInfo))
    {
        DWORD dwError = USB_GetLastError();
		printf("FAILED USB_FileTransfer_V20 USB_TRANS_FILE_DOWNLOAD_START ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
		return;
    }
	else
	{
		printf("SUCCESS USB_FileTransfer_V20 USB_TRANS_FILE_DOWNLOAD_START\r\n");
	}

	while (true)
	{
		if (!USB_FileTransfer_V20(m_lUserID, USB_TRANS_FILE_DOWNLOAD_PROGRESS, &struFileTransferInfo, &struProgressInfo))
		{
			DWORD dwError = USB_GetLastError();
			printf("FAILED USB_FileTransfer_V20 USB_TRANS_FILE_DOWNLOAD_PROGRESS ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
			break;
		}

		//状态判断
		if (struProgressInfo.byState == USB_FILE_TRANSFER_FAIL)
		{
			printf("USB_FileTransfer_V20 USB_TRANS_FILE_DOWNLOAD_PROGRESS byState = [%d]\r\n", struProgressInfo.byState);
			break;
		}

		//传输中，打印进度
		printf("USB_TRANS_FILE_DOWNLOAD_PROGRESS [%d]\r\n", struProgressInfo.byProgress);
		sleep(1);

		//完成判断
		if (struProgressInfo.byState == USB_FILE_TRANSFER_SUCC || struProgressInfo.byProgress == 100)
		{
			break;
		}
	}

	//关闭下载
	if (!USB_FileTransfer_V20(m_lUserID, USB_TRANS_FILE_DOWNLOAD_STOP, &struFileTransferInfo, &struProgressInfo))
	{
		DWORD dwError = USB_GetLastError();
		printf("FAILED USB_FileTransfer_V20 USB_TRANS_FILE_DOWNLOAD_STOP ErrorCode = [%d], ErrorMsg = [%s]\r\n", dwError, USB_GetErrorMsg(dwError));
	}
	else
	{
		printf("SUCCESS USB_FileTransfer_V20 USB_TRANS_FILE_DOWNLOAD_STOP\r\n");
	}
}
