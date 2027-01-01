#ifndef MARKETGATEWAY_H
#define MARKETGATEWAY_H


#include <cstddef>
#include <cstdio>
#include <ctime>
#include <utility>
#include "phmap.h"
#include "PerfUtil.hpp"
#include "PackMessage.hpp"
#include "ConfigUtil.hpp"
#include "FMTLogger.hpp"
#include "TimeUtil.hpp"
#include "StringUtil.hpp"
#include "SPMCQueue.hpp"


class MarketGateWay
{
public:
    virtual bool LoadAPIConfig() = 0;
    virtual void Run() = 0;
    virtual void GetCommitID(std::string& CommitID, std::string& UtilsCommitID) = 0;
    virtual void GetAPIVersion(std::string& APIVersion) = 0;
public:
    explicit MarketGateWay()
    {
    }

    void SetMarketConfig(const ConfigUtil::MarketCenterConfig& config)
    {
        m_MarketCenterConfig = config;
        LoadAPIConfig();
        std::string errorString;
        bool ok = ConfigUtil::LoadTickerList(m_MarketCenterConfig.TickerListPath.c_str(), m_TickerPropertyList, errorString);
        if(ok)
        {
            FMTLOG(fmtlog::INF, "MarketGateWay::LoadTickerList {} successed", m_MarketCenterConfig.TickerListPath);
            for(auto it = m_TickerPropertyList.begin(); it != m_TickerPropertyList.end(); it++)
            {
                m_TickerExchangeMap[it->Ticker] = it->ExchangeID;
                m_TickerPropertyMap[it->Ticker] = *it;
                // FMTLOG(fmtlog::INF, "MarketGateWay::LoadTickerList Ticker:{}", it->Ticker);
            }
        }
        else
        {
            FMTLOG(fmtlog::WRN, "MarketGateWay::LoadTickerList {} failed, {}", m_MarketCenterConfig.TickerListPath, errorString);
        }
    }
protected:
    const phmap::flat_hash_map<
        std::string,
        ConfigUtil::TickerProperty,
        phmap::Hash<std::string>,
        phmap::EqualTo<std::string>>& TickerPropertyMap() const
    {
        return m_TickerPropertyMap;
    }

    static int64_t ToMarketTimestampNs(const char* day, const char* updateTime, int millisecond = 0)
    {
        if(day == nullptr || updateTime == nullptr)
        {
            return 0;
        }

        std::tm timestamp = {};
        int year = 0;
        int month = 0;
        int date = 0;
        int hour = 0;
        int minute = 0;
        int second = 0;
        if(sscanf(day, "%4d%2d%2d", &year, &month, &date) != 3 ||
           sscanf(updateTime, "%d:%d:%d", &hour, &minute, &second) != 3)
        {
            return 0;
        }

        timestamp.tm_year = year - 1900;
        timestamp.tm_mon = month - 1;
        timestamp.tm_mday = date;
        timestamp.tm_hour = hour;
        timestamp.tm_min = minute;
        timestamp.tm_sec = second;
        timestamp.tm_isdst = -1;
        const time_t seconds = std::mktime(&timestamp);
        if(seconds == static_cast<time_t>(-1))
        {
            return 0;
        }
        return static_cast<int64_t>(seconds) * 1000000000LL +
               static_cast<int64_t>(millisecond) * 1000000LL;
    }
protected:
    ConfigUtil::MarketCenterConfig m_MarketCenterConfig;
    std::vector<ConfigUtil::TickerProperty> m_TickerPropertyList;
    phmap::flat_hash_map<std::string, std::string,
                         phmap::Hash<std::string>,
                         phmap::EqualTo<std::string>> m_TickerExchangeMap;
    phmap::flat_hash_map<std::string, ConfigUtil::TickerProperty,
                         phmap::Hash<std::string>,
                         phmap::EqualTo<std::string>> m_TickerPropertyMap;
};

template <typename Tag, fmtlog::LogLevel Level, typename... Args>
static void LogAtLevel(fmt::format_string<Args...> format, Args&&... args)
{
    FMTLOG(Level, format, std::forward<Args>(args)...);
}

template <typename Tag, typename... Args>
static void LogData(fmtlog::LogLevel level,
                    fmt::format_string<Args...> format,
                    Args&&... args)
{
    switch(level)
    {
    case fmtlog::DBG:
        LogAtLevel<Tag, fmtlog::DBG>(format, std::forward<Args>(args)...);
        break;
    case fmtlog::INF:
        LogAtLevel<Tag, fmtlog::INF>(format, std::forward<Args>(args)...);
        break;
    case fmtlog::WRN:
        LogAtLevel<Tag, fmtlog::WRN>(format, std::forward<Args>(args)...);
        break;
    case fmtlog::ERR:
        LogAtLevel<Tag, fmtlog::ERR>(format, std::forward<Args>(args)...);
        break;
    case fmtlog::OFF:
    default:
        break;
    }
}

template <std::size_t N>
static fmt::string_view FixedStringView(const char (&value)[N]) noexcept
{
    std::size_t length = 0;
    while(length < N && value[length] != '\0')
    {
        ++length;
    }
    return fmt::string_view(value, length);
}

static void log_future_data(const Message::TFutureMarketData &data,
                            fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TFutureMarketData>(
            level,
            "MarketGateWay::log_future_data "
            "Colo:{} ExchangeID:{} Ticker:{} TradingDay:{} ActionDay:{} "
            "UpdateTime:{} MillSec:{} LastPrice:{} Volume:{} Turnover:{} "
            "OpenPrice:{} ClosePrice:{} PreClosePrice:{} SettlementPrice:{} "
            "PreSettlementPrice:{} OpenInterest:{} PreOpenInterest:{} "
            "CurrDelta:{} PreDelta:{} HighPrice:{} LowPrice:{} "
            "UpperLimitPrice:{} LowerLimitPrice:{} "
            "BidPrice1:{} BidVolume1:{} AskPrice1:{} AskVolume1:{} "
            "BidPrice2:{} BidVolume2:{} AskPrice2:{} AskVolume2:{} "
            "BidPrice3:{} BidVolume3:{} AskPrice3:{} AskVolume3:{} "
            "BidPrice4:{} BidVolume4:{} AskPrice4:{} AskVolume4:{} "
            "BidPrice5:{} BidVolume5:{} AskPrice5:{} AskVolume5:{} "
            "AveragePrice:{} BandingUpperPrice:{} BandingLowerPrice:{} "
            "RecvMarketTime:{}",
            FixedStringView(data.Colo),
            FixedStringView(data.ExchangeID),
            FixedStringView(data.Ticker),
            FixedStringView(data.TradingDay),
            FixedStringView(data.ActionDay),
            FixedStringView(data.UpdateTime),
            data.MillSec,
            data.LastPrice,
            data.Volume,
            data.Turnover,
            data.OpenPrice,
            data.ClosePrice,
            data.PreClosePrice,
            data.SettlementPrice,
            data.PreSettlementPrice,
            data.OpenInterest,
            data.PreOpenInterest,
            data.CurrDelta,
            data.PreDelta,
            data.HighPrice,
            data.LowPrice,
            data.UpperLimitPrice,
            data.LowerLimitPrice,
            data.BidPrice1,
            data.BidVolume1,
            data.AskPrice1,
            data.AskVolume1,
            data.BidPrice2,
            data.BidVolume2,
            data.AskPrice2,
            data.AskVolume2,
            data.BidPrice3,
            data.BidVolume3,
            data.AskPrice3,
            data.AskVolume3,
            data.BidPrice4,
            data.BidVolume4,
            data.AskPrice4,
            data.AskVolume4,
            data.BidPrice5,
            data.BidVolume5,
            data.AskPrice5,
            data.AskVolume5,
            data.AveragePrice,
            data.BandingUpperPrice,
            data.BandingLowerPrice,
            FixedStringView(data.RecvMarketTime));
}

static void log_cffex_data(const Message::TCFFEXSnapShot &data, fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TCFFEXSnapShot>(
            level,
            "MarketGateWay::log_cffex_data "
            "Ticker:{} TradingDay:{} UpdateTime:{} MillSec:{} LastPrice:{} "
            "Volume:{} Turnover:{} OpenPrice:{} ClosePrice:{} SettlementPrice:{} "
            "OpenInterest:{} CurrDelta:{} HighPrice:{} LowPrice:{} "
            "UpperLimitPrice:{} LowerLimitPrice:{} "
            "BidPrice1:{} BidVolume1:{} AskPrice1:{} AskVolume1:{} "
            "BidPrice2:{} BidVolume2:{} AskPrice2:{} AskVolume2:{} "
            "BidPrice3:{} BidVolume3:{} AskPrice3:{} AskVolume3:{} "
            "BidPrice4:{} BidVolume4:{} AskPrice4:{} AskVolume4:{} "
            "BidPrice5:{} BidVolume5:{} AskPrice5:{} AskVolume5:{} "
            "RecvMarketTime:{}",
            FixedStringView(data.Ticker),
            FixedStringView(data.TradingDay),
            data.UpdateTime,
            data.MillSec,
            data.LastPrice,
            data.Volume,
            data.Turnover,
            data.OpenPrice,
            data.ClosePrice,
            data.SettlementPrice,
            data.OpenInterest,
            data.CurrDelta,
            data.HighPrice,
            data.LowPrice,
            data.UpperLimitPrice,
            data.LowerLimitPrice,
            data.BidPrice1,
            data.BidVolume1,
            data.AskPrice1,
            data.AskVolume1,
            data.BidPrice2,
            data.BidVolume2,
            data.AskPrice2,
            data.AskVolume2,
            data.BidPrice3,
            data.BidVolume3,
            data.AskPrice3,
            data.AskVolume3,
            data.BidPrice4,
            data.BidVolume4,
            data.AskPrice4,
            data.AskVolume4,
            data.BidPrice5,
            data.BidVolume5,
            data.AskPrice5,
            data.AskVolume5,
            data.RecvMarketTime);
}

static void log_shfe_data(const Message::TSHFESnapShot &data, fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TSHFESnapShot>(
            level,
            "MarketGateWay::log_shfe_data "
            "Ticker:{} UpdateTime:{} MillSec:{} LastPrice:{} Volume:{} "
            "Turnover:{} OpenInterest:{} HighPrice:{} LowPrice:{} "
            "UpperLimitPrice:{} LowerLimitPrice:{} TotalBidVolume:{} "
            "TotalBidValue:{} TotalAskVolume:{} TotalAskValue:{} "
            "BidPrice1:{} BidVolume1:{} AskPrice1:{} AskVolume1:{} "
            "BidPrice2:{} BidVolume2:{} AskPrice2:{} AskVolume2:{} "
            "BidPrice3:{} BidVolume3:{} AskPrice3:{} AskVolume3:{} "
            "BidPrice4:{} BidVolume4:{} AskPrice4:{} AskVolume4:{} "
            "BidPrice5:{} BidVolume5:{} AskPrice5:{} AskVolume5:{} "
            "RecvMarketTime:{}",
            FixedStringView(data.Ticker),
            data.UpdateTime,
            data.MillSec,
            data.LastPrice,
            data.Volume,
            data.Turnover,
            data.OpenInterest,
            data.HighPrice,
            data.LowPrice,
            data.UpperLimitPrice,
            data.LowerLimitPrice,
            data.TotalBidVolume,
            data.TotalBidValue,
            data.TotalAskVolume,
            data.TotalAskValue,
            data.BidPrice1,
            data.BidVolume1,
            data.AskPrice1,
            data.AskVolume1,
            data.BidPrice2,
            data.BidVolume2,
            data.AskPrice2,
            data.AskVolume2,
            data.BidPrice3,
            data.BidVolume3,
            data.AskPrice3,
            data.AskVolume3,
            data.BidPrice4,
            data.BidVolume4,
            data.AskPrice4,
            data.AskVolume4,
            data.BidPrice5,
            data.BidVolume5,
            data.AskPrice5,
            data.AskVolume5,
            data.RecvMarketTime);
}

static void log_sse_index(const Message::TSSEIndex &data, fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TSSEIndex>(
            level,
            "MarketGateWay::log_sse_index "
            "SeqNum:{} MsgType:{} MsgLen:{} ExchangeID:{} Year:{} Month:{} "
            "Day:{} SendTime:{} CategoryID:{} MsgSeqID:{} SeqLostFlag:{} "
            "QuoteUpdateTime:{} Symbol:{} SecuType:{} PrevClose:{} OpenPrice:{} "
            "TotalValue:{} HighPrice:{} LowPrice:{} LastPrice:{} TotalVolume:{} "
            "ClosePrice:{} RecvMarketTime:{}",
            data.Header.SeqNum,
            data.Header.MsgType,
            data.Header.MsgLen,
            data.Header.ExchangeID,
            data.Header.Year,
            data.Header.Month,
            data.Header.Day,
            data.Header.SendTime,
            data.Header.CategoryID,
            data.Header.MsgSeqID,
            data.Header.SeqLostFlag,
            data.QuoteUpdateTime,
            FixedStringView(data.Symbol),
            data.SecuType,
            data.PrevClose,
            data.OpenPrice,
            data.TotalValue,
            data.HighPrice,
            data.LowPrice,
            data.LastPrice,
            data.TotalVolume,
            data.ClosePrice,
            data.RecvMarketTime);
}

static void log_sse_tickorder(const Message::TSSETickOrder &data, fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TSSETickOrder>(
            level,
            "MarketGateWay::log_sse_tickorder "
            "SeqNum:{} MsgType:{} MsgLen:{} ExchangeID:{} Year:{} Month:{} "
            "Day:{} SendTime:{} CategoryID:{} MsgSeqID:{} SeqLostFlag:{} "
            "OrderIndex:{} ChannelID:{} Symbol:{} OrderTime:{} OrderType:{} "
            "OrderNo:{} OrderPrice:{} Balance:{} OrderBSFlag:{} BizIndex:{} "
            "RecvMarketTime:{}",
            data.Header.SeqNum,
            data.Header.MsgType,
            data.Header.MsgLen,
            data.Header.ExchangeID,
            data.Header.Year,
            data.Header.Month,
            data.Header.Day,
            data.Header.SendTime,
            data.Header.CategoryID,
            data.Header.MsgSeqID,
            data.Header.SeqLostFlag,
            data.OrderIndex,
            data.ChannelID,
            FixedStringView(data.Symbol),
            data.OrderTime,
            data.OrderType,
            data.OrderNo,
            data.OrderPrice,
            data.Balance,
            data.OrderBSFlag,
            data.BizIndex,
            data.RecvMarketTime);
}

static void log_sse_ticktrade(const Message::TSSETickTrade &data, fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TSSETickTrade>(
            level,
            "MarketGateWay::log_sse_ticktrade "
            "SeqNum:{} MsgType:{} MsgLen:{} ExchangeID:{} Year:{} Month:{} "
            "Day:{} SendTime:{} CategoryID:{} MsgSeqID:{} SeqLostFlag:{} "
            "TradeIndex:{} ChannelID:{} Symbol:{} TradeTime:{} TradePrice:{} "
            "TradeVolume:{} TradeValue:{} TradeBuyNo:{} TradeSellNo:{} "
            "TradeBSFlag:{} BizIndex:{} RecvMarketTime:{}",
            data.Header.SeqNum,
            data.Header.MsgType,
            data.Header.MsgLen,
            data.Header.ExchangeID,
            data.Header.Year,
            data.Header.Month,
            data.Header.Day,
            data.Header.SendTime,
            data.Header.CategoryID,
            data.Header.MsgSeqID,
            data.Header.SeqLostFlag,
            data.TradeIndex,
            data.ChannelID,
            FixedStringView(data.Symbol),
            data.TradeTime,
            data.TradePrice,
            data.TradeVolume,
            data.TradeValue,
            data.TradeBuyNo,
            data.TradeSellNo,
            data.TradeBSFlag,
            data.BizIndex,
            data.RecvMarketTime);
}

static void log_sse_snapshot(const Message::TSSESnapShot &data, fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TSSESnapShot>(
            level,
            "MarketGateWay::log_sse_snapshot "
            "SeqNum:{} MsgType:{} MsgLen:{} ExchangeID:{} Year:{} Month:{} "
            "Day:{} SendTime:{} CategoryID:{} MsgSeqID:{} SeqLostFlag:{} "
            "QuoteUpdateTime:{} Symbol:{} SecuType:{} DataType:{} PrevClose:{} "
            "OpenPrice:{} HighPrice:{} LowPrice:{} LastPrice:{} ClosePrice:{} "
            "InstrumentStatus:{} TradingStatus:{} TradesNumber:{} TotalVolume:{} "
            "TotalValue:{} TotalBidQty:{} WeightedAvgBidPx:{} TotalAskQty:{} "
            "WeightedAvgAskPx:{} YieldToMaturity:{} BidDepth:{} AskDepth:{} "
            "BidPrice1:{} BidVolume1:{} AskPrice1:{} AskVolume1:{} "
            "BidPrice2:{} BidVolume2:{} AskPrice2:{} AskVolume2:{} "
            "BidPrice3:{} BidVolume3:{} AskPrice3:{} AskVolume3:{} "
            "BidPrice4:{} BidVolume4:{} AskPrice4:{} AskVolume4:{} "
            "BidPrice5:{} BidVolume5:{} AskPrice5:{} AskVolume5:{} "
            "BidPrice6:{} BidVolume6:{} AskPrice6:{} AskVolume6:{} "
            "BidPrice7:{} BidVolume7:{} AskPrice7:{} AskVolume7:{} "
            "BidPrice8:{} BidVolume8:{} AskPrice8:{} AskVolume8:{} "
            "BidPrice9:{} BidVolume9:{} AskPrice9:{} AskVolume9:{} "
            "BidPrice10:{} BidVolume10:{} AskPrice10:{} AskVolume10:{} "
            "RecvMarketTime:{}",
            data.Header.SeqNum,
            data.Header.MsgType,
            data.Header.MsgLen,
            data.Header.ExchangeID,
            data.Header.Year,
            data.Header.Month,
            data.Header.Day,
            data.Header.SendTime,
            data.Header.CategoryID,
            data.Header.MsgSeqID,
            data.Header.SeqLostFlag,
            data.QuoteUpdateTime,
            FixedStringView(data.Symbol),
            data.SecuType,
            data.DataType,
            data.PrevClose,
            data.OpenPrice,
            data.HighPrice,
            data.LowPrice,
            data.LastPrice,
            data.ClosePrice,
            data.InstrumentStatus,
            data.TradingStatus,
            data.TradesNumber,
            data.TotalVolume,
            data.TotalValue,
            data.TotalBidQty,
            data.WeightedAvgBidPx,
            data.TotalAskQty,
            data.WeightedAvgAskPx,
            data.YieldToMaturity,
            data.BidDepth,
            data.AskDepth,
            data.Bids[0].Price,
            data.Bids[0].Volume,
            data.Asks[0].Price,
            data.Asks[0].Volume,
            data.Bids[1].Price,
            data.Bids[1].Volume,
            data.Asks[1].Price,
            data.Asks[1].Volume,
            data.Bids[2].Price,
            data.Bids[2].Volume,
            data.Asks[2].Price,
            data.Asks[2].Volume,
            data.Bids[3].Price,
            data.Bids[3].Volume,
            data.Asks[3].Price,
            data.Asks[3].Volume,
            data.Bids[4].Price,
            data.Bids[4].Volume,
            data.Asks[4].Price,
            data.Asks[4].Volume,
            data.Bids[5].Price,
            data.Bids[5].Volume,
            data.Asks[5].Price,
            data.Asks[5].Volume,
            data.Bids[6].Price,
            data.Bids[6].Volume,
            data.Asks[6].Price,
            data.Asks[6].Volume,
            data.Bids[7].Price,
            data.Bids[7].Volume,
            data.Asks[7].Price,
            data.Asks[7].Volume,
            data.Bids[8].Price,
            data.Bids[8].Volume,
            data.Asks[8].Price,
            data.Asks[8].Volume,
            data.Bids[9].Price,
            data.Bids[9].Volume,
            data.Asks[9].Price,
            data.Asks[9].Volume,
            data.RecvMarketTime);
}

static void log_sze_index(const Message::TSZEIndex &data, fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TSZEIndex>(
            level,
            "MarketGateWay::log_sze_index "
            "SeqNum:{} MsgType:{} SecuType:{} SubSecuType:{} Symbol:{} "
            "ExchangeID:{} QuoteUpdateTime:{} ChannelNo:{} SequenceNum:{} "
            "MDStreamID:{} TradesNumber:{} TotalVolume:{} TotolValue:{} "
            "LastPrice:{} PrevClose:{} OpenPrice:{} HighPrice:{} LowPrice:{} "
            "ClosePrice:{} RecvMarketTime:{}",
            data.Header.SeqNum,
            data.Header.MsgType,
            data.Header.SecuType,
            data.Header.SubSecuType,
            FixedStringView(data.Header.Symbol),
            data.Header.ExchangeID,
            data.Header.QuoteUpdateTime,
            data.Header.ChannelNo,
            data.Header.SequenceNum,
            data.Header.MDStreamID,
            data.TradesNumber,
            data.TotalVolume,
            data.TotolValue,
            data.LastPrice,
            data.PrevClose,
            data.OpenPrice,
            data.HighPrice,
            data.LowPrice,
            data.ClosePrice,
            data.RecvMarketTime);
}

static void log_sze_tickorder(const Message::TSZETickOrder &data, fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TSZETickOrder>(
            level,
            "MarketGateWay::log_sze_tickorder "
            "SeqNum:{} MsgType:{} SecuType:{} SubSecuType:{} Symbol:{} "
            "ExchangeID:{} QuoteUpdateTime:{} ChannelNo:{} SequenceNum:{} "
            "MDStreamID:{} Price:{} Volume:{} Side:{} OrderType:{} "
            "RecvMarketTime:{}",
            data.Header.SeqNum,
            data.Header.MsgType,
            data.Header.SecuType,
            data.Header.SubSecuType,
            FixedStringView(data.Header.Symbol),
            data.Header.ExchangeID,
            data.Header.QuoteUpdateTime,
            data.Header.ChannelNo,
            data.Header.SequenceNum,
            data.Header.MDStreamID,
            data.Price,
            data.Volume,
            data.Side,
            data.OrderType,
            data.RecvMarketTime);
}

static void log_sze_ticktrade(const Message::TSZETickTrade &data, fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TSZETickTrade>(
            level,
            "MarketGateWay::log_sze_ticktrade "
            "SeqNum:{} MsgType:{} SecuType:{} SubSecuType:{} Symbol:{} "
            "ExchangeID:{} QuoteUpdateTime:{} ChannelNo:{} SequenceNum:{} "
            "MDStreamID:{} TradeBuyNo:{} TradeSellNo:{} TradePrice:{} "
            "TradeVolume:{} ExecType:{} RecvMarketTime:{}",
            data.Header.SeqNum,
            data.Header.MsgType,
            data.Header.SecuType,
            data.Header.SubSecuType,
            FixedStringView(data.Header.Symbol),
            data.Header.ExchangeID,
            data.Header.QuoteUpdateTime,
            data.Header.ChannelNo,
            data.Header.SequenceNum,
            data.Header.MDStreamID,
            data.TradeBuyNo,
            data.TradeSellNo,
            data.TradePrice,
            data.TradeVolume,
            data.ExecType,
            data.RecvMarketTime);
}

static void log_sze_snapshot(const Message::TSZESnapShot &data, fmtlog::LogLevel level = fmtlog::DBG)
{
    LogData<Message::TSZESnapShot>(
            level,
            "MarketGateWay::log_sze_snapshot "
            "SeqNum:{} MsgType:{} SecuType:{} SubSecuType:{} Symbol:{} "
            "ExchangeID:{} QuoteUpdateTime:{} ChannelNo:{} SequenceNum:{} "
            "MDStreamID:{} TradingPhaseCode:{} TradesNumber:{} TotalVolume:{} "
            "TotalValue:{} PrevClose:{} LastPrice:{} OpenPrice:{} HighPrice:{} "
            "LowPrice:{} ClosePrice:{} TotalBidWVP:{} TotalBidQty:{} "
            "TotalAskWVP:{} TotalAskQty:{} LPV:{} IOPV:{} UpperLimitPrice:{} "
            "LowerLimitPrice:{} OpenInterest:{} "
            "BidPrice1:{} BidVolume1:{} AskPrice1:{} AskVolume1:{} "
            "BidPrice2:{} BidVolume2:{} AskPrice2:{} AskVolume2:{} "
            "BidPrice3:{} BidVolume3:{} AskPrice3:{} AskVolume3:{} "
            "BidPrice4:{} BidVolume4:{} AskPrice4:{} AskVolume4:{} "
            "BidPrice5:{} BidVolume5:{} AskPrice5:{} AskVolume5:{} "
            "BidPrice6:{} BidVolume6:{} AskPrice6:{} AskVolume6:{} "
            "BidPrice7:{} BidVolume7:{} AskPrice7:{} AskVolume7:{} "
            "BidPrice8:{} BidVolume8:{} AskPrice8:{} AskVolume8:{} "
            "BidPrice9:{} BidVolume9:{} AskPrice9:{} AskVolume9:{} "
            "BidPrice10:{} BidVolume10:{} AskPrice10:{} AskVolume10:{} "
            "RecvMarketTime:{}",
            data.Header.SeqNum,
            data.Header.MsgType,
            data.Header.SecuType,
            data.Header.SubSecuType,
            FixedStringView(data.Header.Symbol),
            data.Header.ExchangeID,
            data.Header.QuoteUpdateTime,
            data.Header.ChannelNo,
            data.Header.SequenceNum,
            data.Header.MDStreamID,
            data.TradingPhaseCode,
            data.TradesNumber,
            data.TotalVolume,
            data.TotalValue,
            data.PrevClose,
            data.LastPrice,
            data.OpenPrice,
            data.HighPrice,
            data.LowPrice,
            data.ClosePrice,
            data.TotalBidWVP,
            data.TotalBidQty,
            data.TotalAskWVP,
            data.TotalAskQty,
            data.LPV,
            data.IOPV,
            data.UpperLimitPrice,
            data.LowerLimitPrice,
            data.OpenInterest,
            data.Bids[0].Price,
            data.Bids[0].Volume,
            data.Asks[0].Price,
            data.Asks[0].Volume,
            data.Bids[1].Price,
            data.Bids[1].Volume,
            data.Asks[1].Price,
            data.Asks[1].Volume,
            data.Bids[2].Price,
            data.Bids[2].Volume,
            data.Asks[2].Price,
            data.Asks[2].Volume,
            data.Bids[3].Price,
            data.Bids[3].Volume,
            data.Asks[3].Price,
            data.Asks[3].Volume,
            data.Bids[4].Price,
            data.Bids[4].Volume,
            data.Asks[4].Price,
            data.Asks[4].Volume,
            data.Bids[5].Price,
            data.Bids[5].Volume,
            data.Asks[5].Price,
            data.Asks[5].Volume,
            data.Bids[6].Price,
            data.Bids[6].Volume,
            data.Asks[6].Price,
            data.Asks[6].Volume,
            data.Bids[7].Price,
            data.Bids[7].Volume,
            data.Asks[7].Price,
            data.Asks[7].Volume,
            data.Bids[8].Price,
            data.Bids[8].Volume,
            data.Asks[8].Price,
            data.Asks[8].Volume,
            data.Bids[9].Price,
            data.Bids[9].Volume,
            data.Asks[9].Price,
            data.Asks[9].Volume,
            data.RecvMarketTime);
}

#endif // MARKETGATEWAY_H
