/* USER CODE BEGIN Header */
/**
 ******************************************************************************
  * @file    user_diskio.c
  * @brief   This file includes a diskio driver skeleton to be completed by the user.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
 /* USER CODE END Header */

#ifdef USE_OBSOLETE_USER_CODE_SECTION_0
/*
 * Warning: the user section 0 is no more in use (starting from CubeMx version 4.16.0)
 * To be suppressed in the future.
 * Kept to ensure backward compatibility with previous CubeMx versions when
 * migrating projects.
 * User code previously added there should be copied in the new user sections before
 * the section contents can be deleted.
 */
/* USER CODE BEGIN 0 */
/* USER CODE END 0 */
#endif

/* USER CODE BEGIN DECL */

/* Includes ------------------------------------------------------------------*/
#include <string.h>
#include "ff_gen_drv.h"

#include "sddrv.h"
/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
/* Disk status */
static volatile DSTATUS Stat = STA_NOINIT;

/* USER CODE END DECL */

/* Private function prototypes -----------------------------------------------*/
DSTATUS USER_initialize (BYTE pdrv);
DSTATUS USER_status (BYTE pdrv);
DRESULT USER_read (BYTE pdrv, BYTE *buff, DWORD sector, UINT count);
#if _USE_WRITE == 1
  DRESULT USER_write (BYTE pdrv, const BYTE *buff, DWORD sector, UINT count);
#endif /* _USE_WRITE == 1 */
#if _USE_IOCTL == 1
  DRESULT USER_ioctl (BYTE pdrv, BYTE cmd, void *buff);
#endif /* _USE_IOCTL == 1 */

Diskio_drvTypeDef  USER_Driver =
{
  USER_initialize,
  USER_status,
  USER_read,
#if  _USE_WRITE
  USER_write,
#endif  /* _USE_WRITE == 1 */
#if  _USE_IOCTL == 1
  USER_ioctl,
#endif /* _USE_IOCTL == 1 */
};

/* Private functions ---------------------------------------------------------*/

/**
  * @brief  Initializes a Drive
  * @param  pdrv: Physical drive number (0..)
  * @retval DSTATUS: Operation status
  */
DSTATUS USER_initialize (
	BYTE pdrv           /* Physical drive nmuber to identify the drive */
)
{
  /* USER CODE BEGIN INIT */
  DSTATUS dStat = STA_NOINIT;
  if(pdrv != 0)return dStat;

  if(Stat & STA_NOINIT){
    if(SD_Init()==0){
      Stat &= ~STA_NODISK;
      Stat &= ~STA_NOINIT;
      dStat = Stat;
      printf("FATFS: SD Card initialized successfully\n");
    }else{
      Stat |= STA_NODISK;
      Stat |= STA_NOINIT;
      printf("FATFS: SD Card initialization failed\n");
    }
  }else{
    dStat = Stat;
  }
  return Stat;
  /* USER CODE END INIT */
}

/**
  * @brief  Gets Disk Status
  * @param  pdrv: Physical drive number (0..)
  * @retval DSTATUS: Operation status
  */
DSTATUS USER_status (
	BYTE pdrv       /* Physical drive number to identify the drive */
)
{
  /* USER CODE BEGIN STATUS */
  return RES_OK;
  /* USER CODE END STATUS */
}

/**
  * @brief  Reads Sector(s)
  * @param  pdrv: Physical drive number (0..)
  * @param  *buff: Data buffer to store read data
  * @param  sector: Sector address (LBA)
  * @param  count: Number of sectors to read (1..128)
  * @retval DRESULT: Operation result
  */
DRESULT USER_read (
	BYTE pdrv,      /* Physical drive nmuber to identify the drive */
	BYTE *buff,     /* Data buffer to store read data */
	DWORD sector,   /* Sector address in LBA */
	UINT count      /* Number of sectors to read */
)
{
  /* USER CODE BEGIN READ */
  DRESULT res = RES_OK;
  if(pdrv != 0) return RES_PARERR;
  if(buff == NULL) return RES_PARERR;

  if(Stat & STA_NOINIT) return RES_NOTRDY;

  if(count == 0) return RES_PARERR;

  if(count == 1){
      /* 单扇区读取 */
      if(SD_readDisk(buff, sector, 1) != 0)
        {
            res = RES_ERROR;
        }
    }
    else
    {
        /* 多扇区读取 */
      if(SD_readDisk(buff, sector, count) != 0)
        {
            res = RES_ERROR;
        }
  }
  return res;

  /* USER CODE END READ */
}

/**
  * @brief  Writes Sector(s)
  * @param  pdrv: Physical drive number (0..)
  * @param  *buff: Data to be written
  * @param  sector: Sector address (LBA)
  * @param  count: Number of sectors to write (1..128)
  * @retval DRESULT: Operation result
  */
#if _USE_WRITE == 1
DRESULT USER_write (
	BYTE pdrv,          /* Physical drive nmuber to identify the drive */
	const BYTE *buff,   /* Data to be written */
	DWORD sector,       /* Sector address in LBA */
	UINT count          /* Number of sectors to write */
)
{
  /* USER CODE BEGIN WRITE */
  /* USER CODE HERE */
  DRESULT res = RES_OK;

  if(pdrv != 0) return RES_PARERR;      /* 驱动器号错误 */
  if(buff == NULL) return RES_PARERR;   /* 缓冲区指针为空 */
  /* 检查磁盘是否初始化 */
    if(Stat & STA_NOINIT)
        return RES_NOTRDY;
    
    /* 检查是否只读 */
    if(Stat & STA_PROTECT)
        return RES_WRPRT;
    
    /* 根据扇区数选择写入方式 */
    if(count == 0) return RES_PARERR;     /* 写入0个扇区？ */
    
    if(count == 1)
    {
        /* 单扇区写入 */
        if(SD_writeDisk(buff, sector, 1) != 0)
        {
            res = RES_ERROR;
        }
    }
    else
    {
        /* 多扇区写入 */
        if(SD_writeDisk(buff, sector, count) != 0)
        {
            res = RES_ERROR;
        }
    }
    
    return res;

  /* USER CODE END WRITE */
}
#endif /* _USE_WRITE == 1 */

/**
  * @brief  I/O control operation
  * @param  pdrv: Physical drive number (0..)
  * @param  cmd: Control code
  * @param  *buff: Buffer to send/receive control data
  * @retval DRESULT: Operation result
  */
#if _USE_IOCTL == 1
DRESULT USER_ioctl (
	BYTE pdrv,      /* Physical drive nmuber (0..) */
	BYTE cmd,       /* Control code */
	void *buff      /* Buffer to send/receive control data */
)
{
  /* USER CODE BEGIN IOCTL */
 DRESULT res = RES_ERROR;
    
    if(pdrv != 0) return RES_PARERR;  /* 驱动器号错误 */
    
    /* 检查磁盘是否初始化 */
    if(Stat & STA_NOINIT)
        return RES_NOTRDY;
    
    switch(cmd)
    {
        case CTRL_SYNC:
            /* 确保磁盘写入完成 */
            /* SD卡驱动在写入函数中已经等待忙信号，这里可以直接返回成功 */
            res = RES_OK;
            break;
            
        case GET_SECTOR_COUNT:
            /* 获取总扇区数 */
            if(buff != NULL)
            {
                DWORD sector_count = SD_getSectorCount();
                *((DWORD*)buff) = sector_count;
                res = RES_OK;
            }
            break;
            
        case GET_SECTOR_SIZE:
            /* 获取扇区大小（字节） */
            if(buff != NULL)
            {
                WORD sector_size = 512;  /* SD卡标准扇区大小 */
                *((WORD*)buff) = sector_size;
                res = RES_OK;
            }
            break;
            
        case GET_BLOCK_SIZE:
            /* 获取擦除块大小（扇区数） */
            if(buff != NULL)
            {
                DWORD block_size = 1;  /* SD卡的擦除块通常为多个扇区，这里简化 */
                *((DWORD*)buff) = block_size;
                res = RES_OK;
            }
            break;
          }
  /* USER CODE END IOCTL */
}
#endif /* _USE_IOCTL == 1 */

