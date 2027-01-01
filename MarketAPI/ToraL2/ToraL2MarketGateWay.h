#ifndef TORAL2MARKETGATEWAY_H
#define TORAL2MARKETGATEWAY_H

#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <string.h>
#include <stdio.h>
#include "MarketGateWay.hpp"
#include "ConfigUtil.hpp"
#include "TORATstpLev2MdApi.h"

// using namespace TORALEV2API;

class ToraL2MarketGateWay : public MarketGateWay, public TORALEV2API::CTORATstpLev2MdSpi
{
public:
    explicit ToraL2MarketGateWay();
    virtual ~ToraL2MarketGateWay();
public:
    virtual bool LoadAPIConfig();
    virtual void Run();
    virtual void GetCommitID(std::string& CommitID, std::string& UtilsCommitID);
    virtual void GetAPIVersion(std::string& APIVersion);
protected:
    void CreateSHMQueue();
    void SubscribeMarketData(uint32_t mode = 1);
protected:
    TORALEV2API::CTORATstpLev2MdApi* m_pMdAPI;
    ConfigUtil::ToraMarketConfig m_ToraMarketConfig;
    PerfUtil::SHMSPMCQueue<Message::TSSETickOrder> m_SSETickOrderQueue;
    PerfUtil::SHMSPMCQueue<Message::TSSETickTrade> m_SSETickTradeQueue;
    PerfUtil::SHMSPMCQueue<Message::TSSESnapShot> m_SSESnapShotQueue;
    PerfUtil::SHMSPMCQueue<Message::TSZETickOrder> m_SZETickOrderQueue;
    PerfUtil::SHMSPMCQueue<Message::TSZETickTrade> m_SZETickTradeQueue;
    PerfUtil::SHMSPMCQueue<Message::TSZESnapShot> m_SZESnapShotQueue;
public:
    ///当客户端与交易后台建立起通信连接时（还未登录前），该方法被调用。
    virtual void OnFrontConnected();
    ///当客户端与交易后台通信连接断开时，该方法被调用。当发生这个情况后，API会自动重新连接，客户端可不做处理。
    ///        -3 连接已断开
    ///        -4 网络读失败
    ///        -5 网络写失败
    ///        -6 订阅流错误
    ///        -7 流序号错误
    ///        -8 错误的心跳报文
    ///        -9 错误的报文
    virtual void OnFrontDisconnected(int nReason);
    ///错误应答
    virtual void OnRspError(TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///登录请求响应
    virtual void OnRspUserLogin(TORALEV2API::CTORATstpRspUserLoginField *pRspUserLogin, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///登出请求响应
    virtual void OnRspUserLogout(TORALEV2API::CTORATstpUserLogoutField *pUserLogout, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅行情应答(上海非债券类、深圳非债券类、深圳可转债)
    virtual void OnRspSubMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅行情应答(上海非债券类、深圳非债券类、深圳可转债)
    virtual void OnRspUnSubMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅指数行情应答
    virtual void OnRspSubIndex(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅指数行情应答
    virtual void OnRspUnSubIndex(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅逐笔成交应答(深圳非债券类、深圳可转债)
    virtual void OnRspSubTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅逐笔成交应答(深圳非债券类、深圳可转债)
    virtual void OnRspUnSubTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅逐笔委托应答(深圳非债券类、深圳可转债)
    virtual void OnRspSubOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅逐笔委托应答(深圳非债券类、深圳可转债)
    virtual void OnRspUnSubOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅盘后定价行情应答
    virtual void OnRspSubPHMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅盘后定价行情应答
    virtual void OnRspUnSubPHMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅盘后定价逐笔成交应答
    virtual void OnRspSubPHTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消盘后定价订阅逐笔成交应答
    virtual void OnRspUnSubPHTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅逐笔重传成交应答
    virtual void OnRspSubResendTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅逐笔重传成交应答
    virtual void OnRspUnSubResendTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅逐笔重传委托应答
    virtual void OnRspSubResendOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅逐笔重传委托应答
    virtual void OnRspUnSubResendOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅上海XTS债券行情应答
    virtual void OnRspSubXTSMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅上海XTS债券行情应答
    virtual void OnRspUnSubXTSMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅上海XTS债券逐笔数据应答
    virtual void OnRspSubXTSTick(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅上海XTS债券逐笔数据应答
    virtual void OnRspUnSubXTSTick(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅上海NGTS非债券逐笔数据应答
    virtual void OnRspSubNGTSTick(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅上海NGTS非债券逐笔数据应答
    virtual void OnRspUnSubNGTSTick(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅深圳债券（不包括可转债)行情应答
    virtual void OnRspSubBondMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅深圳债券（不包括可转债)行情应答
    virtual void OnRspUnSubBondMarketData(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅深圳债券（不包括可转债)逐笔成交应答
    virtual void OnRspSubBondTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅深圳债券（不包括可转债)逐笔成交应答
    virtual void OnRspUnSubBondTransaction(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///订阅深圳债券（不包括可转债)逐笔委托应答
    virtual void OnRspSubBondOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///取消订阅深圳债券（不包括可转债)逐笔委托应答
    virtual void OnRspUnSubBondOrderDetail(TORALEV2API::CTORATstpSpecificSecurityField *pSpecificSecurity, TORALEV2API::CTORATstpRspInfoField *pRspInfo, int nRequestID, bool bIsLast);
    ///行情通知(上海非债券类、深圳非债券类、深圳可转债)
    virtual void OnRtnMarketData(TORALEV2API::CTORATstpLev2MarketDataField *pMarketData, const int FirstLevelBuyNum, const int FirstLevelBuyOrderVolumes[], const int FirstLevelSellNum, const int FirstLevelSellOrderVolumes[]);
    //指数行情通知
    virtual void OnRtnIndex(TORALEV2API::CTORATstpLev2IndexField *pIndex);
    //逐笔成交通知(深圳非债券类、深圳可转债)
    virtual void OnRtnTransaction(TORALEV2API::CTORATstpLev2TransactionField *pTransaction);
    //逐笔委托通知(深圳非债券类、深圳可转债)
    virtual void OnRtnOrderDetail(TORALEV2API::CTORATstpLev2OrderDetailField *pOrderDetail);
    ///盘后定价行情通知
    virtual void OnRtnPHMarketData(TORALEV2API::CTORATstpLev2PHMarketDataField *pPHMarketData, const int FirstLevelBuyNum, const int FirstLevelBuyOrderVolumes[], const int FirstLevelSellNum, const int FirstLevelSellOrderVolumes[]);
    //盘后定价逐笔成交通知
    virtual void OnRtnPHTransaction(TORALEV2API::CTORATstpLev2PHTransactionField *pTransaction);
    //逐笔重传成交通知
    virtual void OnRtnResendTransaction(TORALEV2API::CTORATstpLev2ResendTransactionField *pTransaction);
    //逐笔重传委托通知
    virtual void OnRtnResendOrderDetail(TORALEV2API::CTORATstpLev2ResendOrderDetailField *pOrderDetail);
    ///上海XTS债券行情通知
    virtual void OnRtnXTSMarketData(TORALEV2API::CTORATstpLev2XTSMarketDataField *pMarketData, const int FirstLevelBuyNum, const int FirstLevelBuyOrderVolumes[], const int FirstLevelSellNum, const int FirstLevelSellOrderVolumes[]);
    ///上海XTS债券逐笔数据通知
    virtual void OnRtnXTSTick(TORALEV2API::CTORATstpLev2XTSTickField *pTick);
    ///上海NGTS非债券逐笔数据通知
    virtual void OnRtnNGTSTick(TORALEV2API::CTORATstpLev2NGTSTickField *pTick);
    ///深圳债券（不包括可转债)行情通知
    virtual void OnRtnBondMarketData(TORALEV2API::CTORATstpLev2BondMarketDataField *pMarketData, const int FirstLevelBuyNum, const int FirstLevelBuyOrderVolumes[], const int FirstLevelSellNum, const int FirstLevelSellOrderVolumes[]);
    //深圳债券（不包括可转债)逐笔成交通知
    virtual void OnRtnBondTransaction(TORALEV2API::CTORATstpLev2BondTransactionField *pTransaction);
    //深圳债券（不包括可转债)逐笔委托通知
    virtual void OnRtnBondOrderDetail(TORALEV2API::CTORATstpLev2BondOrderDetailField *pOrderDetail);
};

#endif // TORAL2MARKETGATEWAY_H
