#include "sddrv.h"
#include "string.h"

static uint8_t dummyByte = 0xFF;
volatile uint8_t SD_TYPE = 0x00;

static SD_CardType_t sdCardType = SD_TYPE_SDSC;

extern SPI_HandleTypeDef SD_SPI_PORT;

/// @brief 选中SD卡（拉低CS片选线）
void SD_Select(void){
    HAL_GPIO_WritePin(SD_CS_PORT, SD_CS_PIN, GPIO_PIN_RESET);
}

/// @brief 取消选中SD卡（拉高CS片选线）
void SD_Unselect(void){
    HAL_GPIO_WritePin(SD_CS_PORT, SD_CS_PIN, GPIO_PIN_SET);
}

/// @brief SD卡操作延时函数
/// @param ms 延时时间，单位毫秒
void SD_Delay(uint32_t ms){
    HAL_Delay(ms);
}

/// @brief 设置SPI通信速率
/// @param speed SPI预分频器值
void SPI_setSpeed(uint8_t speed){
	assert_param(IS_SPI_BAUDRATE_PRESCALER(speed)); //判断SPI速率有效性
	//while(__HAL_SPI_GET_FLAG(&SD_SPI_PORT, SPI_FLAG_BSY));
	HAL_SPI_DeInit(&SD_SPI_PORT);
    SD_SPI_PORT.Init.BaudRatePrescaler = speed;
	HAL_SPI_Init(&SD_SPI_PORT);
}

/// @brief SPI单字节读写
/// @param txData 要发送的字节数据
/// @return 接收到的字节数据
uint8_t SPI_readWriteByte(uint8_t txData){
	uint8_t rxData;
	if(HAL_SPI_TransmitReceive(&SD_SPI_PORT, &txData, &rxData, 1, 0xFFFF)!=HAL_OK)
		rxData = dummyByte;
	return rxData;
}

/// @brief 向SD卡发送命令
/// @param cmd 命令码
/// @param arg 命令参数
/// @param crc CRC校验值
/// @return SD卡响应（R1格式）
uint8_t SD_sendCMD(uint8_t cmd, uint32_t arg, uint8_t crc)
{
    uint8_t r1;
    uint16_t timeout = 0x1FF;

    /* 确保上一次事务结束 */
    SD_Unselect();
    SPI_readWriteByte(0xFF);

    /* 选中卡 */
    SD_Select();

    /* 发送命令 */
    SPI_readWriteByte(cmd | 0x40);
    SPI_readWriteByte(arg >> 24);
    SPI_readWriteByte(arg >> 16);
    SPI_readWriteByte(arg >> 8);
    SPI_readWriteByte(arg);
    SPI_readWriteByte(crc);

    /* CMD12 特殊处理：skip stuff byte */
    if (cmd == CMD12)
        SPI_readWriteByte(0xFF);

    /* 等待 R1（最高位清零） */
    do {
        r1 = SPI_readWriteByte(0xFF);
    } while ((r1 & 0x80) && --timeout);

    return r1;
}

/// @brief 初始化SD卡
/// @return 初始化状态：0=成功，1=失败
uint8_t SD_Init(void)
{
    uint8_t r1;
    uint8_t r7[4];
    uint8_t ocr[4];

    printf("\r\nSD Card Initializing...\r\n");

    SPI_setSpeed(SPI_BAUDRATEPRESCALER_256);

    /* 80 clocks with CS high */
    SD_Unselect();
    for (uint8_t i = 0; i < 10; i++)
        SPI_readWriteByte(0xFF);

    /* CMD0 */
    do {
        r1 = SD_sendCMD(CMD0, 0, 0x95);
        SD_Unselect();
        SPI_readWriteByte(0xFF);
    } while (r1 != 0x01);

    /* CMD8 */
    r1 = SD_sendCMD(CMD8, 0x1AA, 0x87);
    if (r1 == 0x01) {
        r7[0] = SPI_readWriteByte(0xFF);
        r7[1] = SPI_readWriteByte(0xFF);
        r7[2] = SPI_readWriteByte(0xFF);
        r7[3] = SPI_readWriteByte(0xFF);
    }
    SD_Unselect();
    SPI_readWriteByte(0xFF);

    if (r7[2] != 0x01 || r7[3] != 0xAA) {
        printf("Unsupported voltage or not SD2.0\r\n");
        return 1;
    }

    /* ACMD41 */
    do {
        r1 = SD_sendCMD(CMD55, 0, 0);
        SD_Unselect();
        SPI_readWriteByte(0xFF);

        r1 = SD_sendCMD(CMD41, 0x40000000, 0);
        SD_Unselect();
        SPI_readWriteByte(0xFF);
    } while (r1);

    /* CMD58 */
    r1 = SD_sendCMD(CMD58, 0, 0);
    if (r1 == 0x00) {
        ocr[0] = SPI_readWriteByte(0xFF);
        ocr[1] = SPI_readWriteByte(0xFF);
        ocr[2] = SPI_readWriteByte(0xFF);
        ocr[3] = SPI_readWriteByte(0xFF);
    }
    SD_Unselect();
    SPI_readWriteByte(0xFF);

    if (ocr[0] & 0x40){
		sdCardType =SD_TYPE_SDHC;
        printf("SD Card Type: SDHC\r\n");
	}else{
		sdCardType = SD_TYPE_SDSC;
        printf("SD Card Type: SDSC\r\n");
	}
    SPI_setSpeed(SPI_BAUDRATEPRESCALER_8);

    printf("SD Init Done\r\n");
    return 0;
}

/// @brief 从SD卡接收数据块
/// @param buf 数据接收缓冲区指针
/// @param len 要接收的数据长度
/// @return 接收状态：0=成功，1=失败
uint8_t SD_receiveData(uint8_t *buf, uint16_t len)
{
    uint16_t retry = 0;
    uint8_t token;

    do {
        token = SPI_readWriteByte(0xFF);
        retry++;
        if (retry > 10000)
            return 1;
    } while (token != 0xFE);

    while (len--)
        *buf++ = SPI_readWriteByte(0xFF);

    /* discard CRC */
    SPI_readWriteByte(0xFF);
    SPI_readWriteByte(0xFF);

    return 0;
}

/// @brief 向SD卡发送数据块
/// @param buf 要发送的数据缓冲区指针
/// @param token 数据令牌（0xFE表示单块写入，0xFC表示多块写入开始）
/// @return 发送状态：0=成功，1=失败
uint8_t SD_sendData(const uint8_t *buf, uint8_t token)
{
    uint8_t resp;

    SPI_readWriteByte(token);

    for (uint16_t i = 0; i < 512; i++)
        SPI_readWriteByte(buf[i]);

    /* dummy CRC */
    SPI_readWriteByte(0xFF);
    SPI_readWriteByte(0xFF);

    resp = SPI_readWriteByte(0xFF);
    if ((resp & 0x1F) != 0x05)
        return 1;

    /* wait busy */
    while (SPI_readWriteByte(0xFF) == 0x00);

    return 0;
}

/// @brief 从SD卡读取一个或多个扇区
/// @param buf 数据读取缓冲区指针
/// @param sector 起始扇区号
/// @param cnt 要读取的扇区数量
/// @return 读取状态：0=成功，其他=错误码
uint8_t SD_readDisk(uint8_t *buf, uint32_t sector, uint8_t cnt)
{
    uint8_t r1;

    if (!sdCardType)
        sector <<= 9;

    if (cnt == 1) {
        r1 = SD_sendCMD(CMD17, sector, 0);
        if (r1) return r1;

        if (SD_receiveData(buf, 512)) return 1;
        SD_Unselect();
        SPI_readWriteByte(0xFF);
    } else {
        r1 = SD_sendCMD(CMD18, sector, 0);
        if (r1) return r1;

        while (cnt--) {
            if (SD_receiveData(buf, 512)) break;
            buf += 512;
        }

        SD_sendCMD(CMD12, 0, 0);
        SPI_readWriteByte(0xFF); // skip stuff byte
        SD_Unselect();
        SPI_readWriteByte(0xFF);
    }
    return 0;
}

/// @brief 向SD卡写入一个或多个扇区
/// @param buf 要写入的数据缓冲区指针
/// @param sector 起始扇区号
/// @param cnt 要写入的扇区数量
/// @return 写入状态：0=成功，其他=错误码
uint8_t SD_writeDisk(const uint8_t *buf, uint32_t sector, uint8_t cnt)
{
    uint8_t r1;

    if (!sdCardType)
        sector <<= 9;

    if (cnt == 1) {
        r1 = SD_sendCMD(CMD24, sector, 0);
        if (r1) return r1;

        if (SD_sendData(buf, 0xFE)) return 1;
        SD_Unselect();
        SPI_readWriteByte(0xFF);
    } else {
        SD_sendCMD(CMD55, 0, 0);
        SD_sendCMD(CMD23, cnt, 0);

        r1 = SD_sendCMD(CMD25, sector, 0);
        if (r1) return r1;

        while (cnt--) {
            if (SD_sendData(buf, 0xFC)) break;
            buf += 512;
        }

        SPI_readWriteByte(0xFD);  // stop token
        while (SPI_readWriteByte(0xFF) == 0x00);

        SD_Unselect();
        SPI_readWriteByte(0xFF);
    }
    return 0;
}

/// @brief 获取SD卡扇区总数
/// @return SD卡扇区总数，0表示获取失败
uint32_t SD_getSectorCount(void)
{
    uint8_t csd[16];
    uint32_t sectorCount = 0;
    
    SD_Select();

    if (SD_getCSD(csd) != 0)
    {
        SD_Unselect();
        return 0;
    }
    
    SD_Unselect();
    
    /* 解析CSD结构 */
    uint8_t csdStructure = (csd[0] >> 6) & 0x03;
    
    if (csdStructure == 1)  // SDHC/SDXC
    {
        uint32_t cSize = 
            ((uint32_t)(csd[7] & 0x3F) << 16) |
            ((uint32_t)csd[8] << 8) |
            (uint32_t)csd[9];
        
        sectorCount = (cSize + 1) * 1024UL;
    }
    else  // SDSC
    {
        uint32_t cSize = 
            ((uint32_t)(csd[6] & 0x03) << 10) |
            ((uint32_t)csd[7] << 2) |
            ((uint32_t)(csd[8] & 0xC0) >> 6);
        
        uint32_t cSizeMult = 
            ((uint32_t)(csd[9] & 0x03) << 1) |
            ((uint32_t)(csd[10] & 0x80) >> 7);
        
        uint32_t mult = 1UL << (cSizeMult + 2);
        uint32_t blockNr = (cSize + 1) * mult;
        
        uint32_t readBlLen = csd[5] & 0x0F;
        uint32_t blockLen = 1UL << readBlLen;
        
        uint64_t totalBytes = (uint64_t)blockNr * (uint64_t)blockLen;
        sectorCount = (uint32_t)(totalBytes / 512);
    }
    
    return sectorCount;
}

/// @brief 读取SD卡的CID寄存器（卡片识别寄存器）
/// @param cidData 指向16字节缓冲区的指针，用于存储CID数据
/// @return 错误代码：0=成功，0xFF=参数错误，0x11=读取失败
uint8_t SD_getCID(uint8_t *cidData)
{
    if (cidData == NULL) return 0xFF;
    
    SD_Select();
    
    // 发送CMD10获取CID寄存器
    if (SD_sendCMD(CMD10, 0, 0x01) != 0x00) {
        SD_Unselect();
        SPI_readWriteByte(0xFF); // 额外时钟
        return 0x11; // CID读取失败
    }
    
    // 等待数据令牌
    uint8_t token;
    uint32_t timeout = 0xFFFF;
    do {
        token = SPI_readWriteByte(0xFF);
        timeout--;
        if (timeout == 0) {
            SD_Unselect();
            SPI_readWriteByte(0xFF);
            return 0x11; // 超时
        }
    } while (token == 0xFF);
    
    if (token != 0xFE) {
        SD_Unselect();
        SPI_readWriteByte(0xFF);
        return 0x11; // 无效令牌
    }
    
    // 接收16字节CID数据
    for (int i = 0; i < 16; i++) {
        cidData[i] = SPI_readWriteByte(0xFF);
    }
    
    // 读取并丢弃CRC（2字节）
    SPI_readWriteByte(0xFF);
    SPI_readWriteByte(0xFF);
    
    SD_Unselect();
    SPI_readWriteByte(0xFF); // 额外时钟
    
    return 0; // 成功
}

/// @brief 读取SD卡的CSD寄存器（卡片特定数据寄存器）
/// @param csdData 指向16字节缓冲区的指针，用于存储CSD数据
/// @return 读取状态：0=成功，其他=错误码
uint8_t SD_getCSD(uint8_t *csdData){
	uint8_t r1;
	SD_sendCMD(CMD9,0,0x01);
	r1 = SD_receiveData(csdData, 16);
	if(r1 != 0){
		return r1;
	}
	return 0;
}

/// @brief 获取SD卡总容量（字节）
/// @return SD卡总容量（字节）
uint64_t SD_getCapacity(void)
{
    uint8_t csd[16];
    uint64_t capacityBytes = 0;

    SD_Select();
    if (SD_getCSD(csd) != 0)
    {
        SD_Unselect();
        return 0;
    }

    uint8_t csdStructure = (csd[0] >> 6) & 0x03;

    if (csdStructure == 1)  // CSD版本2.0 (SDHC/SDXC)
    {
        uint32_t cSize = ((uint32_t)(csd[7] & 0x3F) << 16) |
                         ((uint32_t)csd[8] << 8) |
                         (uint32_t)csd[9];
        
        // 使用64位计算，避免溢出
        capacityBytes = (uint64_t)(cSize + 1) * 512UL * 1024UL;
    }
    else  // CSD版本1.0 (SDSC)
    {
        uint32_t cSize = ((uint32_t)(csd[6] & 0x03) << 10) |
                         ((uint32_t)csd[7] << 2) |
                         ((uint32_t)(csd[8] & 0xC0) >> 6);
        
        uint32_t cSizeMult = ((uint32_t)(csd[9] & 0x03) << 1) |
                             ((uint32_t)(csd[10] & 0x80) >> 7);
        
        uint32_t mult = 1UL << (cSizeMult + 2);
        uint32_t blockNr = (cSize + 1) * mult;
        uint32_t readBlLen = csd[5] & 0x0F;
        uint32_t blockLen = 1UL << readBlLen;
        
        capacityBytes = (uint64_t)blockNr * (uint64_t)blockLen;
    }

    SD_Unselect();
    return capacityBytes;
}

/// @brief 获取SD卡容量（MB单位）
/// @return SD卡容量，单位MB
uint32_t SD_getCapacityMB(void)
{
    uint64_t bytes = SD_getCapacity();
    return (uint32_t)(bytes / (1024 * 1024));
}

/// @brief 将制造商ID转换为制造商名称字符串
/// @param id 制造商ID
/// @return 制造商名称字符串指针
static const char* manufacturerIDToString(uint8_t id)
{
    switch(id) {
        case 0x01: return "Panasonic";
        case 0x02: return "Toshiba";
        case 0x03: return "SanDisk";
        case 0x08: return "Silicon Power";
        case 0x18: return "Infineon";
        case 0x1b: return "Samsung";
        case 0x1d: return "Corsair/AData";
        case 0x27: return "Phison";
        case 0x28: return "Lexar";
        case 0x30: return "SanDisk SD3";
        case 0x31: return "Silicon Power";
        case 0x33: return "STMicroelectronics";
        case 0x41: return "Kingston";
        case 0x74: return "Transcend";
        default:   return "Unknown";
    }
}

/// @brief 解析CID寄存器数据
/// @param cid CID寄存器数据指针（16字节）
/// @param info SD卡信息结构体指针
static void parseCID(uint8_t *cid, SD_CardInfo_t *info)
{
    // CID寄存器结构（16字节）:
    // [0]: 制造商ID
    // [1-2]: OEM ID
    // [3-7]: 产品名称
    // [8]: 产品版本
    // [9-12]: 序列号
    // [13]: 制造日期（高3位为年，低4位为月）
    // [14-15]: CRC7（通常不使用）
    
    info->manufacturerID = cid[0];
    
    // OEM ID (2字符，ASCII)
    info->oemID[0] = cid[1];
    info->oemID[1] = cid[2];
    info->oemID[2] = '\0';
    
    // 产品名称 (5字符，ASCII)
    info->productName[0] = cid[3];
    info->productName[1] = cid[4];
    info->productName[2] = cid[5];
    info->productName[3] = cid[6];
    info->productName[4] = cid[7];
    info->productName[5] = '\0';
    
    // 产品版本 (major.minor)
    info->productRevision[0] = (cid[8] >> 4) & 0x0F; // 主版本
    info->productRevision[1] = cid[8] & 0x0F;        // 次版本
    
    // 序列号 (32位)
    info->serialNumber = ((uint32_t)cid[9] << 24) |
                         ((uint32_t)cid[10] << 16) |
                         ((uint32_t)cid[11] << 8) |
                         (uint32_t)cid[12];
   // 制造日期 (MM/YY格式)
    uint8_t dateField = cid[13];
    
    // 月份：低4位 (1-12)
    info->manufacturingMonth = dateField & 0x0F;
    
    // 年份：高4位，但编码方式可能不同
    // 常见编码：0-99 表示 2000-2099
    uint8_t yearOffset = (dateField >> 4) & 0x0F;
    
    // 检查是否为合理的年份偏移
    if (yearOffset <= 99) {
        info->manufacturingYear = 2000 + yearOffset;
    } else {
        // 如果不是标准编码，尝试其他解码方式
        // 有些卡使用：0-15 表示 2000-2015
        info->manufacturingYear = 2000 + (yearOffset & 0x0F);
    }
    
    // 如果月份为0或大于12，可能解析有问题
    if (info->manufacturingMonth == 0 || info->manufacturingMonth > 12) {
        // 可能这个卡使用不同的编码，或者CID数据有问题
        // 我们可以设置一个标志或使用默认值
        info->manufacturingMonth = 0;  // 表示未知
    }
    
    // 注意：制造日期的编码可能因制造商而异，这是最常见的方式
    // 有些卡使用：年 = (dateField >> 4) & 0x0F (0-15表示2000-2015)
    // 有些卡使用更复杂的编码
}

/// @brief 获取SD卡完整信息
/// @param info 指向SD_CardInfo_t结构体的指针
/// @return 错误代码：0=成功，-1=参数错误，-2=CSD读取失败
int8_t SD_getCardInfo(SD_CardInfo_t *info)
{
    uint8_t csd[16];
    uint8_t cid[16];
    
    // 参数检查
    if (info == NULL) {
        return -1;  // 参数错误
    }
    
    // 清零结构体
    memset(info, 0, sizeof(SD_CardInfo_t));
    
    // 检查SD卡是否已初始化
    // 这里假设有一个全局变量或函数可以检查SD卡状态
    // 如果没有，可以尝试读取CSD来检查
    info->isInitialized = 1;  // 假设已初始化，实际应该检查
    
    // 读取CSD寄存器
    if (SD_getCSD(csd) != 0) {
        info->lastError = 0x10;  // CSD读取失败
        info->isInitialized = 0;
        return -2;
    }
    
    // 读取CID寄存器
    if (SD_getCID(cid) != 0) {
        info->lastError = 0x11;  // CID读取失败
        // 不立即返回，可能部分信息还是可用的
    } else {
        // 解析CID信息
        parseCID(cid, info);
    }
    
    // 解析CSD结构
    info->csdStructure = (csd[0] >> 6) & 0x03;
    info->csdVersion = info->csdStructure;  // CSD结构通常表示版本
    
    if (info->csdStructure == 1) {
        // SDHC/SDXC卡 (CSD版本2.0)
        info->cardType = (csd[7] & 0x3F) > 0xFFE ? 3 : 2;  // SDXC: C_SIZE > 0xFFE
        info->isSDHC = 1;
        strcpy(info->cardTypeStr, info->cardType == 3 ? "SDXC" : "SDHC");
        
        // 提取C_SIZE (22 bits)
        info->cSize = ((uint32_t)(csd[7] & 0x3F) << 16) |
                      ((uint32_t)csd[8] << 8) |
                      (uint32_t)csd[9];
        
        // 计算容量和扇区数
        info->sectorCount = (uint64_t)(info->cSize + 1) * 1024ULL;  // 扇区数 = (C_SIZE+1)*1024
        info->capacityBytes = info->sectorCount * 512ULL;          // 字节数 = 扇区数 * 512
        
    } else {
        // SDSC卡 (CSD版本1.0)
        info->cardType = 1;
        info->isSDHC = 0;
        strcpy(info->cardTypeStr, "SDSC");
        
        // 提取C_SIZE (12 bits)
        info->cSize = ((uint32_t)(csd[6] & 0x03) << 10) |
                      ((uint32_t)csd[7] << 2) |
                      ((uint32_t)(csd[8] & 0xC0) >> 6);
        
        // 提取C_SIZE_MULT (3 bits)
        info->cSizeMult = ((uint32_t)(csd[9] & 0x03) << 1) |
                          ((uint32_t)(csd[10] & 0x80) >> 7);
        
        // 提取READ_BL_LEN (4 bits)
        info->readBlLen = csd[5] & 0x0F;
        info->blockLen = 1UL << info->readBlLen;  // 块长度
        
        // 计算容量和扇区数
        uint32_t mult = 1UL << (info->cSizeMult + 2);
        uint32_t blockNr = (info->cSize + 1) * mult;
        uint64_t totalBytes = (uint64_t)blockNr * (uint64_t)info->blockLen;
        
        info->capacityBytes = totalBytes;
        info->sectorCount = totalBytes / 512ULL;  // 转换为512字节扇区
    }
    
    // 计算容量（MB）
    info->capacityMB = (uint32_t)(info->capacityBytes / (1024 * 1024));
    
    // 尝试提取速度信息（从CSD）
    // 传输速度（代码）
    info->transferSpeed = csd[3];
    
    // 根据速度代码确定速度等级
    // 注意：这是简化的，实际需要更多处理
    uint8_t taac = csd[1];
    uint8_t nsac = csd[2];
    // 这里可以添加更复杂的速度等级判断
    
    // 简单判断是否支持高速模式
    info->supportsHighSpeed = (info->transferSpeed >= 0x32) ? 1 : 0;
    
    return 0;  // 成功
}

/// @brief 打印SD卡信息到控制台
/// @param info 指向SD_CardInfo_t结构体的指针
void SD_printCardInfo(SD_CardInfo_t *info)
{
    if (info == NULL) {
        printf("SD card information is empty\n");
        return;
    }
    
    printf("\n=== SD Card Information ===\n");
    
    // Basic Information
    printf("Card Type: %s\n", info->cardTypeStr);
    printf("SDHC Compatible: %s\n", info->isSDHC ? "Yes" : "No");
    printf("CSD Version: %d.%d\n", info->csdVersion + 1, 0);
    
    // Capacity Information
    printf("Total Capacity: %llu bytes\n", info->capacityBytes);
    printf("Total Capacity: %.2f GB\n", info->capacityBytes / (1024.0 * 1024 * 1024));
    printf("Total Capacity: %u MB\n", info->capacityMB);
    printf("Sector Count: %llu (512 bytes/sector)\n", info->sectorCount);
    
    // Manufacturer Information
    if (info->manufacturerID != 0) {
        printf("Manufacturer: %s (ID: 0x%02X)\n", 
               manufacturerIDToString(info->manufacturerID), 
               info->manufacturerID);
        printf("OEM ID: %s\n", info->oemID);
        printf("Product Name: %s\n", info->productName);
        printf("Product Revision: %d.%d\n", 
               info->productRevision[0], info->productRevision[1]);
        printf("Serial Number: 0x%08lX\n", (unsigned long)info->serialNumber);
        printf("Manufacturing Date: %d/%d\n", 
               info->manufacturingMonth, info->manufacturingYear);
    }
    
    // CSD Details
    printf("C_SIZE Value: 0x%lX (%lu)\n", 
           (unsigned long)info->cSize, 
           (unsigned long)info->cSize);
    
    if (info->cardType == 1) {  // SDSC only
        printf("C_SIZE_MULT: %lu\n", (unsigned long)info->cSizeMult);
        printf("READ_BL_LEN: %lu\n", (unsigned long)info->readBlLen);
        printf("Block Length: %lu bytes\n", (unsigned long)info->blockLen);
    }
    
    // Performance Information
    if (info->transferSpeed != 0) {
        printf("Transfer Speed Code: 0x%02X\n", info->transferSpeed);
    }
    if (info->speedClass != 0) {
        printf("Speed Class: %c\n", info->speedClass);
    }
    printf("High Speed Support: %s\n", info->supportsHighSpeed ? "Yes" : "No");
    
    // Status Information
    printf("Initialization Status: %s\n", 
           info->isInitialized ? "Initialized" : "Not Initialized");
    
    if (info->lastError != 0) {
        printf("Last Error Code: 0x%08lX\n", (unsigned long)info->lastError);
    }
    
    printf("================================\n\n");
}