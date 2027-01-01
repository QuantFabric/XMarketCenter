#include "CTPMarketGateWay.h"
#include "XPluginEngine.hpp"

CreateObjectFunc(CTPMarketGateWay);

CTPMarketGateWay::CTPMarketGateWay() : MarketGateWay()
{

}

bool CTPMarketGateWay::LoadAPIConfig()
{
    bool ret = true;
    std::string errorBuffer;
    if(ConfigUtil::LoadCTPMarkeConfig(m_MarketCenterConfig.APIConfig.c_str(), m_CTPMarketConfig, errorBuffer))
    {
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::LoadCTPMarkeConfig {} successed", m_MarketCenterConfig.APIConfig);
        FMTLOG(fmtlog::INF, "CTPMarketGateWay FrontAddr:{} BrokerID:{} Account:{} TickerListPath:{}",
                            m_CTPMarketConfig.FrontAddr, m_CTPMarketConfig.BrokerID,
                            m_CTPMarketConfig.Account, m_CTPMarketConfig.TickerListPath);
        uint32_t sec = 0;
        for(int i = 0; i < m_MarketCenterConfig.IntContinuousAuctionPeriod.size(); i++)
        {
            ConfigUtil::Int64TradingPeriod item = m_MarketCenterConfig.IntContinuousAuctionPeriod.at(i);
            sec += (item.second - item.first);
        }
        uint32_t capacity = m_TickerPropertyMap.size() * sec * 2;
        capacity = ((capacity / 100 ) + 1) * 100;
        m_SharedQueue = PerfUtil::SHMSPMCQueue<Message::TFutureMarketData>::Create(m_MarketCenterConfig.FutureL2.c_str(), capacity);
        if(m_SharedQueue.Valid())
        {
            FMTLOG(fmtlog::INF, "CTPMarketGateWay::SHMSPMCQueue Create successed, FutureL2:{}", m_MarketCenterConfig.FutureL2);
        }  
        else
        {
            FMTLOG(fmtlog::ERR, "CTPMarketGateWay::SHMSPMCQueue Create failed, FutureL2:{}", m_MarketCenterConfig.FutureL2);
        } 
    }
    else
    {
        ret = false;
        FMTLOG(fmtlog::ERR, "CTPMarketGateWay::LoadCTPMarkeConfig {} failed, {}", m_MarketCenterConfig.APIConfig, errorBuffer);
    }
    std::string app_log_path;
    char* p = getenv("APP_LOG_PATH");
    if(p == NULL)
    {
        char buffer[256] = {0};
        getcwd(buffer, sizeof(buffer));
        app_log_path = buffer;
    }
    else
    {
        app_log_path = p;
    }
    // 创建flow目录
    std::string flowPath = app_log_path;
    flowPath = app_log_path + "/flow/";
    mkdir(flowPath.c_str(), S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH);
    return ret;
}

void CTPMarketGateWay::Run()
{
    std::string app_log_path;
    char* p = getenv("APP_LOG_PATH");
    if(p == NULL)
    {
        char buffer[256] = {0};
        getcwd(buffer, sizeof(buffer));
        app_log_path = buffer;
    }
    else
    {
        app_log_path = p;
    }
    // 指定CTP flow目录
    std::string flow = app_log_path + "/flow/";
    // 创建行情API实例
    m_pMdUserApi = CThostFtdcMdApi::CreateFtdcMdApi(flow.c_str(), 
                                                    m_CTPMarketConfig.IsUsingUdp, 
                                                    m_CTPMarketConfig.IsMulticast, 
                                                    m_CTPMarketConfig.IsProductionMode);
    // 注册事件类
    m_pMdUserApi->RegisterSpi(this);
    // 设置行情前置地址
    m_pMdUserApi->RegisterFront(const_cast<char *>(m_CTPMarketConfig.FrontAddr.c_str()));
    m_pMdUserApi->Init();
    FMTLOG(fmtlog::INF, "CTPMarketGateWay::Start FrontAddress:{}", m_CTPMarketConfig.FrontAddr);
    // 等到线程退出
    m_pMdUserApi->Join();
}

void CTPMarketGateWay::GetCommitID(std::string& CommitID, std::string& UtilsCommitID)
{
    CommitID = SO_COMMITID;
    UtilsCommitID = SO_UTILS_COMMITID;
}

void CTPMarketGateWay::GetAPIVersion(std::string& APIVersion)
{
    APIVersion = API_VERSION;
}

void CTPMarketGateWay::OnFrontConnected()
{
    FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnFrontConnected 建立网络连接成功");
    CThostFtdcReqUserLoginField loginReq;
    memset(&loginReq, 0, sizeof(loginReq));
    strcpy(loginReq.BrokerID, m_CTPMarketConfig.BrokerID.c_str());
    strcpy(loginReq.UserID, m_CTPMarketConfig.Account.c_str());
    strcpy(loginReq.Password, m_CTPMarketConfig.Password.c_str());
    FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnFrontConnected FrontAddr:{} BrokerID:{} UserID:{}",
                        m_CTPMarketConfig.FrontAddr, m_CTPMarketConfig.BrokerID, m_CTPMarketConfig.Account);
    static int requestID = 0;
    int rt = m_pMdUserApi->ReqUserLogin(&loginReq, requestID++);
    if (!rt)
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::ReqUserLogin 发送登录请求成功");
    else
        FMTLOG(fmtlog::WRN, "CTPMarketGateWay::ReqUserLogin 发送登录请求失败");
}

void CTPMarketGateWay::OnFrontDisconnected(int nReason)
{
    char buffer[32] = {0};
    sprintf(buffer, "0X%X", nReason);
    FMTLOG(fmtlog::WRN, "CTPMarketGateWay::OnFrontDisconnected 网络连接断开, 错误码:{}", buffer);
}

void CTPMarketGateWay::OnRspUserLogin(CThostFtdcRspUserLoginField *pRspUserLogin, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    bool bResult = pRspInfo && (pRspInfo->ErrorID != 0);
    if (bIsLast && !bResult)
    {
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUserLogin 账户登录成功");
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUserLogin 交易日:{}", pRspUserLogin->TradingDay);
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUserLogin 登录时间:{}", pRspUserLogin->LoginTime);
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUserLogin 经纪商:{}", pRspUserLogin->BrokerID);
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUserLogin 账户名:{}", pRspUserLogin->UserID);
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUserLogin SystemName:{}", pRspUserLogin->SystemName);
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUserLogin ApiVersion:{}", m_pMdUserApi->GetApiVersion());

        // 读取合约配置
        int total_count = m_TickerPropertyList.size();
        int batch_size = 50;
        int n = total_count / batch_size;
        int mod = total_count % batch_size;
        if(n == 0)
        {
            batch_size = mod;
        }
        int i = 0;
        for(; i < n; i++)
        {
            char* instruments[batch_size];
            for(int j = 0; j < batch_size; j++)
            {
                instruments[j] = new char[32];
                memset(instruments[j], 0, 32);
                strncpy(instruments[j], m_TickerPropertyList[i * batch_size + j].Ticker.c_str(), 32);
            }
            // 开始订阅行情
            int rt = m_pMdUserApi->SubscribeMarketData(instruments, batch_size);
            if (!rt)
                FMTLOG(fmtlog::INF, "CTPMarketGateWay::SubscribeMarketData 第{}批次{}个合约发送订阅行情请求成功", i, batch_size);
            else
                FMTLOG(fmtlog::WRN, "CTPMarketGateWay::SubscribeMarketData 第{}批次{}个合约发送订阅行情请求失败", i, batch_size);

            for (size_t j = 0; j < batch_size; j++)
            {
                delete[] instruments[j];
                instruments[j] = NULL;
            }
        }
        if(mod > 0)
        {
            batch_size = mod;
            char* instruments[batch_size];
            for(int j = 0; j < batch_size; j++)
            {
                instruments[j] = new char[32];
                memset(instruments[j], 0, 32);
                strncpy(instruments[j], m_TickerPropertyList[i * batch_size + j].Ticker.c_str(), 32);
            }
            // 开始订阅行情
            int rt = m_pMdUserApi->SubscribeMarketData(instruments, batch_size);
            if (!rt)
                FMTLOG(fmtlog::INF, "CTPMarketGateWay::SubscribeMarketData 第{}批次{}个合约发送订阅行情请求成功", i, batch_size);
            else
                FMTLOG(fmtlog::WRN, "CTPMarketGateWay::SubscribeMarketData 第{}批次{}个合约发送订阅行情请求失败", i, batch_size);

            for (size_t j = 0; j < batch_size; j++)
            {
                delete[] instruments[j];
                instruments[j] = NULL;
            }
        }
    }
    else
    {
        FMTLOG(fmtlog::WRN, "CTPMarketGateWay::OnRspUserLogin 返回错误，ErrorID={}, {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
    }
}

void CTPMarketGateWay::OnRspUserLogout(CThostFtdcUserLogoutField *pUserLogout, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    bool bResult = pRspInfo && (pRspInfo->ErrorID != 0);
    if (!bResult)
    {
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUserLogout 账户登出成功");
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUserLogout 经纪商:{}", pUserLogout->BrokerID);
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUserLogout 账户:{}", pUserLogout->UserID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "CTPMarketGateWay::OnRspUserLogout 返回错误，ErrorID={}, {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
    }  
}

void CTPMarketGateWay::OnRspError(CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    bool bResult = pRspInfo && (pRspInfo->ErrorID != 0);
    if (bResult)
    {
        FMTLOG(fmtlog::WRN, "CTPMarketGateWay::OnRspError 返回错误，ErrorID={}, {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
    }
}

void CTPMarketGateWay::OnRspSubMarketData(CThostFtdcSpecificInstrumentField *pSpecificInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    bool bResult = pRspInfo && (pRspInfo->ErrorID != 0);
    if (!bResult && pSpecificInstrument != NULL)
    {
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspSubMarketData 订阅行情成功 合约代码:{}", pSpecificInstrument->InstrumentID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "CTPMarketGateWay::OnRspSubMarketData 返回错误，ErrorID={}, {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
    }
}

void CTPMarketGateWay::OnRspUnSubMarketData(CThostFtdcSpecificInstrumentField *pSpecificInstrument, CThostFtdcRspInfoField *pRspInfo, int nRequestID, bool bIsLast)
{
    bool bResult = pRspInfo && (pRspInfo->ErrorID != 0);
    FMTLOG(fmtlog::DBG, "CTPMarketGateWay::OnRspUnSubMarketData ErrorID={}, ErrorMsg={} nRequestID={} bIsLast={}", pRspInfo->ErrorID, pRspInfo->ErrorMsg, nRequestID, bIsLast);
    if (!bResult)
    {
        FMTLOG(fmtlog::INF, "CTPMarketGateWay::OnRspUnSubMarketData 取消订阅行情成功 合约代码:{}", pSpecificInstrument->InstrumentID);
    }
    else
    {
        FMTLOG(fmtlog::WRN, "CTPMarketGateWay::OnRspUnSubMarketData 返回错误，ErrorID={}, {}", pRspInfo->ErrorID, pRspInfo->ErrorMsg);
    }
}

void CTPMarketGateWay::OnRtnDepthMarketData(CThostFtdcDepthMarketDataField *pDepthMarketData)
{
    // 处理订阅合约行情数据
    auto it = m_TickerExchangeMap.find(pDepthMarketData->InstrumentID);
    if (it != m_TickerExchangeMap.end())
    {
        memset(&m_MarketData, 0, sizeof(m_MarketData));
        ParseMarketData(*pDepthMarketData, m_MarketData);
        // 写入共享内存队列
        if(!m_SharedQueue->Push(m_MarketData))
        {
            FMTLOG(fmtlog::ERR, "CTPMarketGateWay::ParseMarketData Push msg to Queue failed");
            log_future_data(m_MarketData, fmtlog::ERR);
        }
        else
        {
            log_future_data(m_MarketData);
        }
    }
}

void CTPMarketGateWay::ParseMarketData(const CThostFtdcDepthMarketDataField& depthMarketData, Message::TFutureMarketData &tickData)
{
    // numeric_limits<double>::max()
    strncpy(tickData.ExchangeID, depthMarketData.ExchangeID, sizeof(tickData.ExchangeID));
    strncpy(tickData.Ticker, depthMarketData.InstrumentID, sizeof(tickData.Ticker));
    strncpy(tickData.TradingDay, depthMarketData.TradingDay, sizeof(tickData.TradingDay));
    strncpy(tickData.ActionDay, depthMarketData.ActionDay, sizeof(tickData.ActionDay));
    strncpy(tickData.UpdateTime, depthMarketData.UpdateTime, sizeof(tickData.UpdateTime));
    tickData.MillSec = depthMarketData.UpdateMillisec;
    tickData.LastPrice = depthMarketData.LastPrice;
    tickData.Volume = depthMarketData.Volume;
    tickData.Turnover = depthMarketData.Turnover;
    tickData.PreSettlementPrice = depthMarketData.PreSettlementPrice;
    tickData.SettlementPrice = depthMarketData.SettlementPrice;
    tickData.PreOpenInterest = depthMarketData.PreOpenInterest;
    tickData.OpenInterest = depthMarketData.OpenInterest;
    tickData.OpenPrice = depthMarketData.OpenPrice;
    tickData.ClosePrice = depthMarketData.ClosePrice;
    tickData.PreClosePrice = depthMarketData.PreClosePrice;
    tickData.HighPrice = depthMarketData.HighestPrice;
    tickData.LowPrice = depthMarketData.LowestPrice;
    tickData.UpperLimitPrice = depthMarketData.UpperLimitPrice;
    tickData.LowerLimitPrice = depthMarketData.LowerLimitPrice;
    tickData.PreDelta = depthMarketData.PreDelta;
    tickData.CurrDelta = depthMarketData.CurrDelta;

    tickData.BidPrice1 = depthMarketData.BidPrice1;
    tickData.BidVolume1 = depthMarketData.BidVolume1;
    tickData.AskPrice1 = depthMarketData.AskPrice1;
    tickData.AskVolume1 = depthMarketData.AskVolume1;

    tickData.BidPrice2 = depthMarketData.BidPrice2;
    tickData.BidVolume2 = depthMarketData.BidVolume2;
    tickData.AskPrice2 = depthMarketData.AskPrice2;
    tickData.AskVolume2 = depthMarketData.AskVolume2;

    tickData.BidPrice3 = depthMarketData.BidPrice3;
    tickData.BidVolume3 = depthMarketData.BidVolume3;
    tickData.AskPrice3 = depthMarketData.AskPrice3;
    tickData.AskVolume3 = depthMarketData.AskVolume3;

    tickData.BidPrice4 = depthMarketData.BidPrice4;
    tickData.BidVolume4 = depthMarketData.BidVolume4;
    tickData.AskPrice4 = depthMarketData.AskPrice4;
    tickData.AskVolume4 = depthMarketData.AskVolume4;

    tickData.BidPrice5 = depthMarketData.BidPrice5;
    tickData.BidVolume5 = depthMarketData.BidVolume5;
    tickData.AskPrice5 = depthMarketData.AskPrice5;
    tickData.AskVolume5 = depthMarketData.AskVolume5;

    tickData.AveragePrice = depthMarketData.AveragePrice;
    tickData.BandingUpperPrice = depthMarketData.BandingUpperPrice;
    tickData.BandingLowerPrice = depthMarketData.BandingLowerPrice;
    strncpy(tickData.RecvMarketTime, TimeUtil::GetCurrentTimeUs(), sizeof(tickData.RecvMarketTime));
}
