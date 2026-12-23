// SR9700Ethernet: macOS driver for CoreChip SR9700 USB Ethernet adapters (0fe6:9700).
#pragma once
#include <IOKit/IOLib.h>
#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/network/IOEthernetController.h>
#include <IOKit/network/IOEthernetInterface.h>
#include <IOKit/network/IOGatedOutputQueue.h>
#include <IOKit/usb/IOUSBHostDevice.h>
#include <IOKit/usb/IOUSBHostInterface.h>
#include <IOKit/usb/IOUSBHostPipe.h>
#include <IOKit/usb/StandardUSB.h>

class SR9700Ethernet : public IOEthernetController {
    OSDeclareDefaultStructors(SR9700Ethernet)
public:
    bool init(OSDictionary *props) override;
    void free() override;
    bool start(IOService *provider) override;
    void stop(IOService *provider) override;
    bool willTerminate(IOService *provider, IOOptionBits options) override;
    bool didTerminate(IOService *provider, IOOptionBits options, bool *defer) override;

    bool createWorkLoop() override;
    IOWorkLoop *getWorkLoop() const override;
    IOOutputQueue *createOutputQueue() override;
    bool configureInterface(IONetworkInterface *netif) override;
    IOReturn enable(IONetworkInterface *netif) override;
    IOReturn disable(IONetworkInterface *netif) override;
    UInt32 outputPacket(mbuf_t packet, void *param) override;
    IOReturn getHardwareAddress(IOEthernetAddress *address) override;
    IOReturn setPromiscuousMode(bool active) override;
    IOReturn setMulticastMode(bool active) override;
    IOReturn setMulticastList(IOEthernetAddress *addrs, UInt32 count) override;
    const OSString *newVendorString() const override;
    const OSString *newModelString() const override;

private:
    enum { kRxCount = 4, kRxSize = 4096, kTxCount = 8, kTxSize = 2048, kMaxFrame = 1518, kMinFrame = 60 };
    struct Buffer { IOBufferMemoryDescriptor *memory; volatile UInt32 busy; };

    bool openDevice();
    void closeDevice();
    bool allocateBuffers();
    IOReturn readRegisters(uint8_t reg, void *data, uint16_t length);
    IOReturn writeRegister(uint8_t reg, uint8_t value);
    IOReturn writeReceiveControl(bool enabled);
    IOReturn queueRead(UInt32 index);
    void parseReceive(const uint8_t *data, uint32_t length);
    void stopTraffic();
    void checkLink(IOTimerEventSource *timer);
    static void readDone(void *owner, void *param, IOReturn status, uint32_t bytes);
    static void writeDone(void *owner, void *param, IOReturn status, uint32_t bytes);

    IOUSBHostDevice *device;
    IOUSBHostInterface *interface;
    IOUSBHostPipe *inPipe, *outPipe;
    IOWorkLoop *workLoop;
    IOTimerEventSource *timer;
    IOEthernetInterface *netif;
    IOOutputQueue *queue;
    IONetworkStats *stats;
    OSDictionary *mediumDict;
    IONetworkMedium *medium10, *medium100;
    IOEthernetAddress mac;
    Buffer rx[kRxCount], tx[kTxCount];
    volatile UInt32 rxErrors;
    volatile bool running, gone, stalled;
    bool deviceOpen, interfaceOpen, promiscuous, linkUp;
    uint32_t linkSpeed;
};
