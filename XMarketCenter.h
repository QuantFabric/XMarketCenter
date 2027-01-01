#ifndef MARKETCENTER_H
#define MARKETCENTER_H

#include <algorithm>
#include "phmap.h"
#include "Singleton.hpp"
#include "ConfigUtil.hpp"
#include "PackMessage.hpp"
#include "XPluginEngine.hpp"
#include "MarketAPI/MarketGateWay.hpp"
#include "HPPackClient.h"
#include "DataLogger.hpp"
#include "FMTLogger.hpp"


class XMarketCenter
{
public:
    explicit XMarketCenter();
    virtual ~XMarketCenter();
    bool LoadConfig(const char *yml);
    void SetCommand(const std::string& cmd);
    void LoadMarketGateWay(const std::string& soPath);
    void Run();
protected:
    // pull Market Data
    void PullMarketData();
    void InitAppStatus();
    void UpdateAppStatus(const std::string& cmd, Message::TAppStatus& AppStatus);
private:
    ConfigUtil::MarketCenterConfig m_MarketCenterConfig;
    std::vector<ConfigUtil::TickerProperty> m_TickerPropertyVec;
    phmap::flat_hash_map<std::string, std::string,
                         phmap::Hash<std::string>,
                         phmap::EqualTo<std::string>> m_TickerExchangeMap;
    phmap::flat_hash_map<std::string, int,
                         phmap::Hash<std::string>,
                         phmap::EqualTo<std::string>> m_TickerIndexMap;
    std::string m_Command;
    HPPackClient *m_PackClient;
    MarketGateWay* m_MarketGateWay;
    std::thread* m_pPullThread;
};

#endif // MARKETCENTER_H
