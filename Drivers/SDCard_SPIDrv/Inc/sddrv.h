#ifndef __SDDRV_H_
#define __SDDRV_H_

#include "main.h"

#define SD_SPI_PORT hspi1


#define SD_CS_PORT  GPIOA
#define SD_CS_PIN   GPIO_PIN_3

#define SD_TYPE_MMC     0
#define SD_TYPE_V1      1
#define SD_TYPE_V2      2
#define SD_TYPE_V2HC    4

#define DUMMY_BYTE				 0xFF 
#define MSD_BLOCKSIZE			 512

//CMD定义
#define CMD0    0       //卡复位
#define CMD1    1
#define CMD8    8       //命令8 ，SEND_IF_COND
#define CMD9    9       //命令9 ，读CSD数据
#define CMD10   10      //命令10，读CID数据
#define CMD12   12      //命令12，停止数据传输
#define CMD16   16      //命令16，设置SectorSize 应返回0x00
#define CMD17   17      //命令17，读sector
#define CMD18   18      //命令18，读Multi sector
#define CMD23   23      //命令23，设置多sector写入前预先擦除N个block
#define CMD24   24      //命令24，写sector
#define CMD25   25      //命令25，写Multi sector
#define CMD41   41      //命令41，应返回0x00
#define CMD55   55      //命令55，应返回0x01
#define CMD58   58      //命令58，读OCR信息
#define CMD59   59      //命令59，使能/禁止CRC，应返回0x00

//数据写入回应字
#define MSD_DATA_OK                0x05
#define MSD_DATA_CRC_ERROR         0x0B
#define MSD_DATA_WRITE_ERROR       0x0D
#define MSD_DATA_OTHER_ERROR       0xFF

//SD卡回应标记字
#define MSD_RESPONSE_NO_ERROR      0x00
#define MSD_IN_IDLE_STATE          0x01
#define MSD_ERASE_RESET            0x02
#define MSD_ILLEGAL_COMMAND        0x04
#define MSD_COM_CRC_ERROR          0x08
#define MSD_ERASE_SEQUENCE_ERROR   0x10
#define MSD_ADDRESS_ERROR          0x20
#define MSD_PARAMETER_ERROR        0x40
#define MSD_RESPONSE_FAILURE       0xFF

typedef struct               /* Card Specific Data */
{
  uint8_t  CSDStruct;            /* CSD structure */
  uint8_t  SysSpecVersion;       /* System specification version */
  uint8_t  Reserved1;            /* Reserved */
  uint8_t  TAAC;                 /* Data read access-time 1 */
  uint8_t  NSAC;                 /* Data read access-time 2 in CLK cycles */
  uint8_t  MaxBusClkFrec;        /* Max. bus clock frequency */
  uint16_t CardComdClasses;      /* Card command classes */
  uint8_t  RdBlockLen;           /* Max. read data block length */
  uint8_t  PartBlockRead;        /* Partial blocks for read allowed */
  uint8_t  WrBlockMisalign;      /* Write block misalignment */
  uint8_t  RdBlockMisalign;      /* Read block misalignment */
  uint8_t  DSRImpl;              /* DSR implemented */
  uint8_t  Reserved2;            /* Reserved */
  uint32_t DeviceSize;           /* Device Size */
  uint8_t  MaxRdCurrentVDDMin;   /* Max. read current @ VDD min */
  uint8_t  MaxRdCurrentVDDMax;   /* Max. read current @ VDD max */
  uint8_t  MaxWrCurrentVDDMin;   /* Max. write current @ VDD min */
  uint8_t  MaxWrCurrentVDDMax;   /* Max. write current @ VDD max */
  uint8_t  DeviceSizeMul;        /* Device size multiplier */
  uint8_t  EraseGrSize;          /* Erase group size */
  uint8_t  EraseGrMul;           /* Erase group size multiplier */
  uint8_t  WrProtectGrSize;      /* Write protect group size */
  uint8_t  WrProtectGrEnable;    /* Write protect group enable */
  uint8_t  ManDeflECC;           /* Manufacturer default ECC */
  uint8_t  WrSpeedFact;          /* Write speed factor */
  uint8_t  MaxWrBlockLen;        /* Max. write data block length */
  uint8_t  WriteBlockPaPartial;  /* Partial blocks for write allowed */
  uint8_t  Reserved3;            /* Reserded */
  uint8_t  ContentProtectAppli;  /* Content protection application */
  uint8_t  FileFormatGrouop;     /* File format group */
  uint8_t  CopyFlag;             /* Copy flag (OTP) */
  uint8_t  PermWrProtect;        /* Permanent write protection */
  uint8_t  TempWrProtect;        /* Temporary write protection */
  uint8_t  FileFormat;           /* File Format */
  uint8_t  ECC;                  /* ECC code */
  uint8_t  CSD_CRC;              /* CSD CRC */
  uint8_t  Reserved4;            /* always 1*/
}
MSD_CSD;

typedef struct				 /*Card Identification Data*/
{
  uint8_t  ManufacturerID;       /* ManufacturerID */
  uint16_t OEM_AppliID;          /* OEM/Application ID */
  uint32_t ProdName1;            /* Product Name part1 */
  uint8_t  ProdName2;            /* Product Name part2*/
  uint8_t  ProdRev;              /* Product Revision */
  uint32_t ProdSN;               /* Product Serial Number */
  uint8_t  Reserved1;            /* Reserved1 */
  uint16_t ManufactDate;         /* Manufacturing Date */
  uint8_t  CID_CRC;              /* CID CRC */
  uint8_t  Reserved2;            /* always 1 */
}
MSD_CID;

typedef struct
{
  MSD_CSD CSD;
  MSD_CID CID;
  uint32_t Capacity;              /* Card Capacity */
  uint32_t BlockSize;             /* Card Block Size */
  uint16_t RCA;
  uint8_t CardType;
  uint32_t SpaceTotal;            /* Total space size in file system */
  uint32_t SpaceFree;      	     /* Free space size in file system */
}
MSD_CARDINFO, *PMSD_CARDINFO;

typedef enum {
    SD_TYPE_SDSC = 0,
    SD_TYPE_SDHC = 1
} SD_CardType_t;

// SD卡信息结构体
typedef struct {
    // 基本信息
    uint8_t  cardType;           // 卡类型：0=未知, 1=SDSC, 2=SDHC, 3=SDXC
    uint8_t  isSDHC;             // 是否是SDHC/SDXC卡（兼容性标志）
    char     cardTypeStr[16];    // 卡类型字符串
    
    // 容量信息
    uint64_t capacityBytes;      // 总容量（字节）
    uint32_t capacityMB;         // 总容量（MB）
    uint64_t sectorCount;        // 扇区数（每个扇区512字节）
    
    // CSD寄存器信息
    uint8_t  csdVersion;         // CSD版本：0=版本1.0, 1=版本2.0
    uint8_t  csdStructure;       // CSD结构（0或1）
    uint32_t cSize;              // C_SIZE值
    uint32_t cSizeMult;          // C_SIZE_MULT值（仅SDSC）
    uint32_t readBlLen;          // READ_BL_LEN值（仅SDSC）
    uint32_t blockLen;           // 块长度（字节）（仅SDSC）
    
    // CID寄存器信息
    uint8_t  manufacturerID;     // 制造商ID
    char     oemID[3];           // OEM ID（2字符+结束符）
    char     productName[6];     // 产品名称（5字符+结束符）
    uint8_t  productRevision[2]; // 产品版本（major.minor）
    uint32_t serialNumber;       // 序列号
    uint16_t manufacturingYear;  // 制造年份
    uint8_t  manufacturingMonth; // 制造月份
    
    // 性能信息（可选）
    uint8_t  transferSpeed;      // 传输速度（代码）
    char     speedClass;         // 速度等级（C2, C4, C6, C10）
    uint8_t  supportsHighSpeed;  // 是否支持高速模式
    
    // 状态信息
    uint8_t  isInitialized;      // 是否已初始化
    uint32_t lastError;          // 最后一次错误代码
} SD_CardInfo_t;

void SD_Select(void);
void SD_Unselect(void);
void SD_Delay(uint32_t ms);

uint8_t SD_Init(void);
uint32_t SD_getSectorCount(void);
uint8_t SD_sendCMD(uint8_t cmd, uint32_t arg, uint8_t crc);
uint8_t SD_getCID(uint8_t *cidData);
uint8_t SD_getCSD(uint8_t *csdData);
int8_t SD_getCardInfo(SD_CardInfo_t *info);
void SD_printCardInfo(SD_CardInfo_t *info);

uint8_t SD_sendData(const uint8_t *buf, uint8_t token);
uint8_t SD_receiveData(uint8_t *buf, uint16_t len);
uint8_t SD_readDisk(uint8_t *buf, uint32_t sector, uint8_t cnt);
uint8_t SD_writeDisk(const uint8_t *buf, uint32_t sector, uint8_t cnt);

void SPI_setSpeed(uint8_t speed);
uint8_t SPI_readWriteByte(uint8_t txData);

uint64_t SD_getCapacity(void);
uint32_t SD_getCapacityMB(void);
void SD_writeFileToCard(uint8_t fileName[], BYTE writeBuff[], uint8_t bufSize);


#endif