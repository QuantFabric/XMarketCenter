#include "DataLogger.hpp"

#include <cstdlib>

#include "spdlog/async.h"
#include "spdlog/pattern_formatter.h"
#include "spdlog/sinks/basic_file_sink.h"
#include "spdlog/spdlog.h"

struct DataLogger::Impl
{
    void Init(const std::string& exchangeID, const std::string& tradingDay)
    {
        std::string dataLogPath = getenv("DATA_LOG_PATH");
        std::string logName = dataLogPath + "/" + exchangeID + "_" + tradingDay + ".csv";

        spdlog::init_thread_pool(1024 * 10, 1);
        auto fileSink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(logName);
        fileSink->set_pattern("%v");
        logger = std::make_shared<spdlog::async_logger>(exchangeID, fileSink, spdlog::thread_pool(), spdlog::async_overflow_policy::overrun_oldest);
        spdlog::register_logger(logger);
    }

    std::shared_ptr<spdlog::logger> logger;
};

DataLogger::DataLogger(): m_Impl(new Impl())
{
}

DataLogger::~DataLogger() = default;

void DataLogger::WriteFutureMarketData(const Message::TFutureMarketData& data)
{
    if(nullptr == m_Impl->logger)
    {
        m_Impl->Init(data.ExchangeID, data.TradingDay);
    }

    m_Impl->logger->info("{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}",
        data.ExchangeID,
        data.Ticker,
        data.TradingDay,
        data.ActionDay,
        data.UpdateTime,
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
        data.AveragePrice,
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
        data.AskVolume5);
}
