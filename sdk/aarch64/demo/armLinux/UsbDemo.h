#ifndef __USBDEMO_H
#define __USBDEMO_H

#define MAX_USB_DEV_LEN 64
#define BUFFER_LEN 1024 * 1024 
#define USB_UPGRADE_FAILED     0
#define USB_UPGRADE_SUCCESS    1
#define USB_UPGRADE_TRANS      2
#define USB_UPGRADE_FLASH_FAILED 4
#define USB_UPGRADE_TYPE_UNMATCH 5

//热成像命令码
#define CUSTOM_PRINT_MENU					0
#define CUSTOM_THERMAL_BASE                 0
#define CUSTOM_GET_SDK_VERSION		  (CUSTOM_THERMAL_BASE+1)			//打印SDK版本号
#define CUSTOM_USB_INIT				  (CUSTOM_THERMAL_BASE+2)			//SDK初始化
#define CUSTOM_SET_LOGTOFILE		  (CUSTOM_THERMAL_BASE+3)			//开启SDK日志
#define CUSTOM_GET_DEVICE_COUNT		  (CUSTOM_THERMAL_BASE+4)			//获取设备数量
#define CUSTOM_ENUM_DEVICE			  (CUSTOM_THERMAL_BASE+5)			//枚举设备信息
#define CUSTOM_LOGIN_DEVICE			  (CUSTOM_THERMAL_BASE+6)			//登陆设备
#define CUSTOM_GET_SYSTEM_DEVICE_INFO     (CUSTOM_THERMAL_BASE+7)      //获取设备信息
#define CUSTOM_SET_SYSTEM_REBOOT     (CUSTOM_THERMAL_BASE+8)      //设备重启
#define CUSTOM_SET_SYSTEM_RESET     (CUSTOM_THERMAL_BASE+9)      //恢复默认
#define CUSTOM_GET_SYSTEM_HARDWARE_SERVER     (CUSTOM_THERMAL_BASE+10)     //获取硬件服务参数
#define CUSTOM_SET_SYSTEM_HARDWARE_SERVER     (CUSTOM_THERMAL_BASE+11)      //设置硬件服务参数
#define CUSTOM_GET_SYSTEM_LOCALTIME     (CUSTOM_THERMAL_BASE+12)    //获取系统本地时间
#define CUSTOM_SET_SYSTEM_LOCALTIME     (CUSTOM_THERMAL_BASE+13)     //设置系统本地时间
#define CUSTOM_GET_IMAGE_BRIGHTNESS     (CUSTOM_THERMAL_BASE+14)   //获取图像亮度参数
#define CUSTOM_SET_IMAGE_BRIGHTNESS     (CUSTOM_THERMAL_BASE+15)    //设置图像亮度参数
#define CUSTOM_GET_IMAGE_CONTRAST     (CUSTOM_THERMAL_BASE+16)   //获取图像对比度参数
#define CUSTOM_SET_IMAGE_CONTRAST     (CUSTOM_THERMAL_BASE+17)    //设置图像对比度参数
#define CUSTOM_SET_SYSTEM_UPDATE_FIRMWARE     (CUSTOM_THERMAL_BASE+18)    //设备升级
#define CUSTOM_SET_IMAGE_BACKGROUND_CORRECT     (CUSTOM_THERMAL_BASE+19)   //一键背景校正
#define CUSTOM_GET_SYSTEM_DIAGNOSED_DATA     (CUSTOM_THERMAL_BASE+20)       //诊断信息导出
#define CUSTOM_SET_IMAGE_MANUAL_CORRECT     (CUSTOM_THERMAL_BASE+21)    //一键手动校正
#define CUSTOM_GET_IMAGE_ENHANCEMENT     (CUSTOM_THERMAL_BASE+22)    //获取图像增强参数
#define CUSTOM_SET_IMAGE_ENHANCEMENT     (CUSTOM_THERMAL_BASE+23)     //设置图像增强参数
#define CUSTOM_GET_IMAGE_VIDEO_ADJUST     (CUSTOM_THERMAL_BASE+24)      //获取视频调整参数
#define CUSTOM_SET_IMAGE_VIDEO_ADJUST     (CUSTOM_THERMAL_BASE+25)       //设置视频调整参数
#define CUSTOM_GET_THERMOMETRY_BASIC_PARAM     (CUSTOM_THERMAL_BASE+26)       //获取测温基本参数
#define CUSTOM_SET_THERMOMETRY_BASIC_PARAM     (CUSTOM_THERMAL_BASE+27)        //设置测温基本参数
#define CUSTOM_GET_THERMOMETRY_MODE                    (CUSTOM_THERMAL_BASE+28)         //获取测温模式
#define CUSTOM_SET_THERMOMETRY_MODE                    (CUSTOM_THERMAL_BASE+29)         //设置测温模式
#define CUSTOM_GET_THERMOMETRY_REGIONS         (CUSTOM_THERMAL_BASE+30)     //获取测温规则参数
#define CUSTOM_SET_THERMOMETRY_REGIONS         (CUSTOM_THERMAL_BASE+31)      //设置测温规则参数
#define CUSTOM_GET_THERMAL_ALG_VERSION                 (CUSTOM_THERMAL_BASE+32)        //获取热成像相关算法版本信息
#define CUSTOM_GET_THERMAL_STREAM_PARAM                (CUSTOM_THERMAL_BASE+33)        //获取热成像码流参数
#define CUSTOM_SET_THERMAL_STREAM_PARAM                (CUSTOM_THERMAL_BASE+34)         //设置热成像码流参数
#define CUSTOM_GET_TEMPERATURE_CORRECT         (CUSTOM_THERMAL_BASE+35)         //获取测温修正参数
#define CUSTOM_SET_TEMPERATURE_CORRECT         (CUSTOM_THERMAL_BASE+36)          //设置测温修正参数
#define CUSTOM_GET_BLACK_BODY                  (CUSTOM_THERMAL_BASE+37)             //获取黑体参数
#define CUSTOM_SET_BLACK_BODY                  (CUSTOM_THERMAL_BASE+38)              //设置黑体参数
#define CUSTOM_GET_BODYTEMP_COMPENSATION       (CUSTOM_THERMAL_BASE+39)          //获取体温补偿参数
#define CUSTOM_SET_BODYTEMP_COMPENSATION       (CUSTOM_THERMAL_BASE+40)           //设置体温补偿参数
#define CUSTOM_GET_JPEGPIC_WITH_APPENDDATA     (CUSTOM_THERMAL_BASE+41)   //获取热图
#define CUSTOM_GET_ROI_MAX_TEMPERATURE_SEARCH  (CUSTOM_THERMAL_BASE+42)    //ROI最高温信息查询
#define CUSTOM_GET_P2P_PARAM                   (CUSTOM_THERMAL_BASE+43)   //获取全屏测温参数
#define CUSTOM_SET_P2P_PARAM                   (CUSTOM_THERMAL_BASE+44)   //设置全屏测温参数
#define CUSTOM_POST_DOUBLE_LIGHTS_CORRECT       (CUSTOM_THERMAL_BASE+45)        //双光校准
#define CUSTOM_GET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL      (CUSTOM_THERMAL_BASE+46)      //获取双光校准坐标控制参数
#define CUSTOM_SET_DOUBLE_LIGHTS_CORRECT_POINTS_CTRL       (CUSTOM_THERMAL_BASE+47)      //设置双光校准坐标控制参数
#define CUSTOM_GET_THERMOMETRY_CALIBRATION_FILE      (CUSTOM_THERMAL_BASE+48)      //测温标定文件导出
#define CUSTOM_SET_THERMOMETRY_CALIBRATION_FILE       (CUSTOM_THERMAL_BASE+49)      //测温标定文件导入
#define CUSTOM_GET_DEVICE_UPGRADE_STATE					(CUSTOM_THERMAL_BASE+50)   //获取设备升级状态
#define CUSTOM_USBSDK_PREVIEW							(CUSTOM_THERMAL_BASE+51)   //预览
#define CUSTOM_START_STREAM_CALLBACK							(CUSTOM_THERMAL_BASE+52)   //取流
#define CUSTOM_STOP_STREAM_CALLBACK							(CUSTOM_THERMAL_BASE+53)   //取流
#define CUSTOM_DEVICE_LOGOUT							(CUSTOM_THERMAL_BASE+54)   //注销
#define CUSTOM_CLEANUP 						(CUSTOM_THERMAL_BASE+55)   //反初始化
#define CUSTOM_CLOSE_UPGRADE				(CUSTOM_THERMAL_BASE+57)
//#define CUSTOM_PREVIEW_STABALITY			(CUSTOM_THERMAL_BASE+58)
#define CUSTOM_GET_VIDEO_CAP			(CUSTOM_THERMAL_BASE + 59)		//获取视频
#define CUSTOM_GET_AUDIO_CAP			(CUSTOM_THERMAL_BASE + 60) 		//获取音频能力   不支持
#define CUSTOM_GET_VIDEO_PARAM			(CUSTOM_THERMAL_BASE + 61)		//获取视频参数   
#define CUSTOM_SET_VIDEO_PARAM			(CUSTOM_THERMAL_BASE + 62)		//设置视频参数
#define CUSTOM_SET_SRC_STREAM_TYPE		(CUSTOM_THERMAL_BASE + 63)		//设置流类型    不支持
#define CUSTOM_SET_AUDIO_PARAM			(CUSTOM_THERMAL_BASE + 64)		//设置音频类型   不支持
//
//稳定性测试用例
//#define CUSTOM_GET_DEVICE_COUNT_AND_ENUM_DEVICE							(CUSTOM_THERMAL_BASE+100)   //循环获取设备数量，枚举设备信息

#define KEYBOARD_INPUT_FAILED   -1  //键盘输入失败或退出


class UsbDemo{
public:
	UsbDemo();
	void Usage(void);
	BOOL CheckInit();
	void UsbImplement();
	void FuncEnumDevices();
	void FuncLoginDevices();
	void GetSystemDeviceInfo();
	void SetSystemReboot();
	void SetSystemReset();
	void GetSystemHardwareServer();
	void SetSystemHardwareServer();
	void GetSystemLocalTime();
	void SetSystemLocalTime();
	void GetImageBrightness();
	void SetImageBrightness();
	void GetImageContrast();
	void SetImageContrast();
	void SetSystemUpdateFirmware();
	void SetImageBackgroundCorrect();
	void GetSystemDiagnoseData();
	void SetImageManualCorrect();
	void GetImageEnhance();
	void SetImageEnhancement();
	void GetImageVideoAdjust();
	void SetImageVideoAdjust();
	void GetThermometryBasicParam();
	void SetThermometryBasicParam();
	void GetThermometryMode();
	void SetThermometryMode();
	void GetThermometryRegions();
	void SetThermometryRegions();
	void GetThermalAlgVersion();
	void GetThermalStreamParam();
	void SetThermalStreamParam();
	void GetTemperatureCorrect();
	void SetTemperatureCorrect();
	void GetBlackBody();
	void SetBlackBody();
	void GetBodytempCompensation();
	void SetBodytempCompensation();
	void GetJpegpicWithAppenddata();
	void GetRoiMaxTemperatureSearch();
	void GetP2PParam();
	void SetP2PParam();
	void PostDoubleLightsCorrect();
	void GetDoubleLightsCorrectPointsCtrl();
	void SetDoubleLightsCorrectPointCtrl();
	void GetThermometryCalibrationFile();
	void SetThermometryCalibrationFile();
	void GetDeviceUpgradeState();
	const int CheckBoardInput();	
	void UsbPreview();
	void UsbStartStreamCallback();
    void UsbStopStreamCallback();
	void DeviceLogout();
    void PreviewStability();
    void CloseUpgradeHandle();
    void GetCamVideoCap();
    void GetCamAudioCap();
    void UsbGetVideoParam();
    void UsbSetVideoParam();
    void UsbSetSrcStreamType();
    void UsbSetAudioParam();

private:
	int m_iDevNum; //设备个数
	int m_lUserID;
	int m_iDevIndex;
	int m_nTimeout;
	bool m_bUpgrade;
	bool m_bResource;
    int m_iCallBackChannel; //码流回调句柄
	USB_DEVICE_INFO m_aDevInfo[MAX_USB_DEV_LEN];
	USB_USER_LOGIN_INFO m_struCurUsbLoginInfo;
	long m_lUpgradeHandle;
	pthread_t m_tid;
	USB_UPGRADE_STATE_INFO m_struUpgradeState;

	USB_VIDEO_CAPACITY m_CamVideoCap[100];
    USB_AUDIO_PARAM    m_CamAudioCap[100];
	int m_nVideoCapCount;
	int m_nAudioCapCount;
	bool m_bPreviewAudio;
	bool m_bCaptureAudio;
	//typedef void(__stdcall *fnStreamCallBack)(LONG handle, USB_FRAME_INFO *pFrameInfo, void* pUser);
	static void __stdcall DeviceCallBack(LONG handle, USB_FRAME_INFO *pFrameInfo, void* pUser);
	void DeviceCallBackLocal(LONG handle, USB_FRAME_INFO *pFrameInfo, void* pUser);

};


//void* GetDeviceUpgradeState(void* param);

#endif

