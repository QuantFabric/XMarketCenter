#include "XMarketCenter.h"
#include "StringUtil.hpp"
#include "TimeUtil.hpp"

using namespace std;
XMarketCenter::XMarketCenter()
{
    m_PackClient = NULL;
    m_MarketGateWay = NULL;
}

XMarketCenter::~XMarketCenter()
{
    if (NULL != m_PackClient)
    {
        delete m_PackClient;
        m_PackClient = NULL;
        delete m_MarketGateWay;
        m_MarketGateWay = NULL;
    }
}

bool XMarketCenter::LoadConfig(const char *yml)
{
    bool ret = true;
    std::string errorBuffer;
    if(ConfigUtil::LoadMarketCenterConfig(yml, m_MarketCenterConfig, errorBuffer))
    {
        FMTLOG(fmtlog::INF, "XMarketCenter::LoadConfig {} successed", yml);
        FMTLOG(fmtlog::INF, "MarketCenter::LoadConfig ExchangeID:{} ServerIP:{} Port:{} APIConfig:{} TickerListPath:{} ToMonitor:{}",
                m_MarketCenterConfig.ExchangeID, m_MarketCenterConfig.ServerIP, m_MarketCenterConfig.Port, 
                m_MarketCenterConfig.APIConfig, m_MarketCenterConfig.TickerListPath, m_MarketCenterConfig.ToMonitor);
        FMTLOG(fmtlog::INF, "MarketCenter::LoadConfig FutureL2:{} SSEIndex:{} SSETickOrder:{} SSETickTrade:{} SSESnapShot:{} "
                            "SZEIndex:{} SZETickOrder:{} SZETickTrade:{} SZESnapShot:{} ",
                m_MarketCenterConfig.FutureL2, m_MarketCenterConfig.SSEIndex, m_MarketCenterConfig.SSETickOrder, m_MarketCenterConfig.SSETickTrade, 
                m_MarketCenterConfig.SSESnapShot, m_MarketCenterConfig.SZEIndex, m_MarketCenterConfig.SZETickOrder,
                m_MarketCenterConfig.SZETickTrade, m_MarketCenterConfig.SZESnapShot);
    }
    else
    {
        ret = false;
        FMTLOG(fmtlog::ERR, "XMarketCenter::LoadConfig {} failed, {}", yml, errorBuffer);
    }
    if(ConfigUtil::LoadTickerList(m_MarketCenterConfig.TickerListPath.c_str(), m_TickerPropertyVec, errorBuffer))
    {
        FMTLOG(fmtlog::INF, "XMarketCenter::LoadTickerList {} successed", m_MarketCenterConfig.TickerListPath);
        for(auto it = m_TickerPropertyVec.begin(); it != m_TickerPropertyVec.end(); ++it)
        {
            if(m_MarketCenterConfig.ExchangeID == it->ExchangeID)
            {
                m_TickerExchangeMap[it->Ticker] = it->ExchangeID;
            }
            m_TickerIndexMap[it->Ticker] = it->Index;
        }
    }
    else
    {
        ret = false;
        FMTLOG(fmtlog::ERR, "XMarketCenter::LoadTickerList {} failed, {}", m_MarketCenterConfig.TickerListPath, errorBuffer);
    }
    return ret;
}

void XMarketCenter::SetCommand(const std::string& cmd)
{
    m_Command = cmd;
    FMTLOG(fmtlog::INF, "XMarketCenter::SetCommand cmd:{}", m_Command);
}

void XMarketCenter::LoadMarketGateWay(const std::string& soPath)
{
    std::string errorString;
    m_MarketGateWay = XPluginEngine<MarketGateWay>::LoadPlugin(soPath, errorString);
    if(NULL == m_MarketGateWay)
    {
        FMTLOG(fmtlog::ERR, "XMarketCenter::LoadMarketGateWay {} failed, {}", soPath, errorString);
        sleep(1);
        exit(-1);
    }
    else
    {
        FMTLOG(fmtlog::INF, "XMarketCenter::LoadMarketGateWay {} successed", soPath);
        m_MarketGateWay->SetMarketConfig(m_MarketCenterConfig);
    }
}

void XMarketCenter::Run()
{
    // 信息采集客户端
    m_PackClient = new HPPackClient(m_MarketCenterConfig.ServerIP.c_str(), m_MarketCenterConfig.Port);
    m_PackClient->Start();
    sleep(1);
    m_PackClient->Login(m_MarketCenterConfig.ExchangeID.c_str());
    sleep(1);
    Message::PackMessage message;
    memset(&message, 0, sizeof(message));
    message.MessageType = Message::EMessageType::EEventLog;
    message.EventLog.Level = Message::EEventLogLevel::EINFO;
    strncpy(message.EventLog.App, "XMarketCenter", sizeof(message.EventLog.App));
    snprintf(message.EventLog.Event, sizeof(message.EventLog.Event), 
            "XMarketCenter %s Start", m_MarketCenterConfig.ExchangeID.c_str());
    strncpy(message.EventLog.UpdateTime, TimeUtil::GetCurrentTimeUs(), sizeof(message.EventLog.UpdateTime));
    m_PackClient->SendData(reinterpret_cast<const unsigned char *>(&message), sizeof(message));

    // Update App Status
    InitAppStatus();

    m_pPullThread = new std::thread(&XMarketCenter::PullMarketData, this);
    m_pPullThread->join();
}

void XMarketCenter::PullMarketData()
{
    bool ret = Utils::ThreadBind(pthread_self(), m_MarketCenterConfig.CPUSET.at(0));
    if(NULL != m_MarketGateWay)
    {
        FMTLOG(fmtlog::INF, "XMarketCenter::PullMarketData start thread to pull Market Data. CPU:{} ret:{}", m_MarketCenterConfig.CPUSET.at(0), ret);
        m_MarketGateWay->Run();
    }
}


void XMarketCenter::InitAppStatus()
{
    Message::PackMessage message;
    message.MessageType = Message::EMessageType::EAppStatus;
    UpdateAppStatus(m_Command, message.AppStatus);
    m_PackClient->SendData((const unsigned char*)&message, sizeof(message));
}

void XMarketCenter::UpdateAppStatus(const std::string& cmd, Message::TAppStatus& AppStatus)
{
    std::vector<std::string> ItemVec;
    StringUtil::Split(cmd, " ", ItemVec);
    std::string Account;
    for(int i = 0; i < ItemVec.size(); i++)
    {
        if(StringUtil::EqualWith(ItemVec.at(i), "-a"))
        {
            Account = ItemVec.at(i + 1);
            break;
        }
    }
    strncpy(AppStatus.Account, Account.c_str(), sizeof(AppStatus.Account));

    std::vector<std::string> Vec;
    StringUtil::Split(ItemVec.at(0), "/", Vec);
    std::string AppName = Vec.at(Vec.size() - 1);
    strncpy(AppStatus.AppName, AppName.c_str(), sizeof(AppStatus.AppName));
    AppStatus.PID = getpid();
    strncpy(AppStatus.Status, "Start", sizeof(AppStatus.Status));

    char command[512] = {0};
    std::string AppLogPath;
    char* p = getenv("APP_LOG_PATH");
    if(p == NULL)
    {
        AppLogPath = "./log/";
    }
    else
    {
        AppLogPath = p;
    }
    sprintf(command, "nohup %s > %s/%s_%s_run.log 2>&1 &", cmd.c_str(), AppLogPath.c_str(), 
            AppName.c_str(), AppStatus.Account);
    strncpy(AppStatus.StartScript, command, sizeof(AppStatus.StartScript));
    std::string SoCommitID;
    std::string SoUtilsCommitID;
    m_MarketGateWay->GetCommitID(SoCommitID, SoUtilsCommitID);
    std::string CommitID = std::string(APP_COMMITID) + ":" + SoCommitID + ":" + SHMSERVER_COMMITID;
    strncpy(AppStatus.CommitID, CommitID.c_str(), sizeof(AppStatus.CommitID));
    std::string UtilsCommitID = std::string(UTILS_COMMITID) + ":" + SoUtilsCommitID;
    strncpy(AppStatus.UtilsCommitID, UtilsCommitID.c_str(), sizeof(AppStatus.UtilsCommitID));
    std::string APIVersion;
    m_MarketGateWay->GetAPIVersion(APIVersion);
    strncpy(AppStatus.APIVersion, APIVersion.c_str(), sizeof(AppStatus.APIVersion));
    strncpy(AppStatus.StartTime, TimeUtil::GetCurrentTimeUs(), sizeof(AppStatus.StartTime));
    strncpy(AppStatus.LastStartTime, TimeUtil::GetCurrentTimeUs(), sizeof(AppStatus.LastStartTime));
    strncpy(AppStatus.UpdateTime, TimeUtil::GetCurrentTimeUs(), sizeof(AppStatus.UpdateTime));
}
