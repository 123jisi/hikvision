#ifndef _TRANSMISSION_DEVICE_H_
#define _TRANSMISSION_DEVICE_H_

#include "DeviceBase.h"


//传显命令码
#define TRANSMISSION_BASE								8
#define TRANSMISSION_UPLOAD					(TRANSMISSION_BASE + 1)	//上传文件
#define TRANSMISSION_DOWNLOAD      			(TRANSMISSION_BASE + 2)	//下载文件


class TransmissionDevice : public DeviceBase
{
public:
	TransmissionDevice();
	virtual void Usage(void);
	virtual void UsbImplement();
	virtual void DoBusiness(int iType);
	virtual int  GetDeviceType() { return TRANSMISSION_DEVICE; }

private:
	void UploadFile();
	void DownloadFile();
};


#endif
