#include "SR9700Ethernet.hpp"
#include <libkern/OSAtomic.h>

#define LOG(fmt, ...) IOLog("SR9700Ethernet: " fmt "\n", ##__VA_ARGS__)
#define super IOEthernetController
OSDefineMetaClassAndStructors(SR9700Ethernet, IOEthernetController)

using namespace StandardUSB;

// Chip registers
enum : uint8_t { kNCR = 0x00, kNSR = 0x01, kRCR = 0x05, kPAR = 0x10, kPRR = 0x1F };
enum : uint8_t { kNCRReset = 0x01, kNSRLink = 0x40, kNSRSpeed10 = 0x80, kPRRPhyReset = 0x01,
    kRCREnable = 0x01, kRCRPromiscuous = 0x02, kRCRAllMulticast = 0x08, kRCRDropCRC = 0x10, kRCRDropLong = 0x20 };
enum : uint8_t { kReadRegisters = 0, kWriteRegister = 3 };
enum { kRequestTimeoutMS = 1000, kMaxReadErrors = 16, kReceiveOK = 0x40 };

// MARK: Life cycle

bool SR9700Ethernet::init(OSDictionary *props) {
    if (!super::init(props)) return false;
    bzero(rx, sizeof(rx));
    bzero(tx, sizeof(tx));
    return true;
}

void SR9700Ethernet::free() {
    OSSafeReleaseNULL(inPipe);
    OSSafeReleaseNULL(outPipe);
    OSSafeReleaseNULL(interface);
    OSSafeReleaseNULL(device);
    for (auto &b : rx) OSSafeReleaseNULL(b.memory);
    for (auto &b : tx) OSSafeReleaseNULL(b.memory);
    OSSafeReleaseNULL(mediumDict);
    OSSafeReleaseNULL(timer);
    OSSafeReleaseNULL(workLoop);
    super::free();
}

bool SR9700Ethernet::start(IOService *provider) {
    IOUSBHostDevice *candidate = OSDynamicCast(IOUSBHostDevice, provider);
    if (!candidate || !super::start(provider)) return false;
    device = candidate;
    device->retain();

    mediumDict = OSDictionary::withCapacity(2);
    medium10 = IONetworkMedium::medium(kIOMediumEthernet10BaseT, 10 * 1000000);
    medium100 = IONetworkMedium::medium(kIOMediumEthernet100BaseTX, 100 * 1000000);
    bool ok = mediumDict && medium10 && medium100 &&
        IONetworkMedium::addMedium(mediumDict, medium10) && IONetworkMedium::addMedium(mediumDict, medium100);
    if (medium10) medium10->release();      // the dictionary keeps them
    if (medium100) medium100->release();
    ok = ok && publishMediumDictionary(mediumDict);

    timer = ok ? IOTimerEventSource::timerEventSource(this,
        OSMemberFunctionCast(IOTimerEventSource::Action, this, &SR9700Ethernet::checkLink)) : nullptr;
    ok = timer && workLoop->addEventSource(timer) == kIOReturnSuccess;

    if (ok && allocateBuffers() && openDevice()) {
        queue = getOutputQueue();
        if (queue && attachInterface(reinterpret_cast<IONetworkInterface **>(&netif), true)) {
            LOG("ready, address %02x:%02x:%02x:xx:xx:xx", mac.bytes[0], mac.bytes[1], mac.bytes[2]);
            return true;
        }
    }
    LOG("could not start");
    stop(provider);
    return false;
}

bool SR9700Ethernet::willTerminate(IOService *provider, IOOptionBits options) {
    gone = true;
    stopTraffic();
    return super::willTerminate(provider, options);
}

bool SR9700Ethernet::didTerminate(IOService *provider, IOOptionBits options, bool *defer) {
    closeDevice();
    return super::didTerminate(provider, options, defer);
}

void SR9700Ethernet::stop(IOService *provider) {
    gone = true;
    stopTraffic();
    if (netif) {
        detachInterface(netif, true);
        OSSafeReleaseNULL(netif);
    }
    if (timer) {
        timer->cancelTimeout();
        if (workLoop) workLoop->removeEventSource(timer);
    }
    closeDevice();
    super::stop(provider);
}

bool SR9700Ethernet::createWorkLoop() {
    // A private work loop lets USB requests finish on the USB controller's thread.
    if (!workLoop) workLoop = IOWorkLoop::workLoop();
    return workLoop != nullptr;
}

IOWorkLoop *SR9700Ethernet::getWorkLoop() const { return workLoop; }

IOOutputQueue *SR9700Ethernet::createOutputQueue() {
    return IOGatedOutputQueue::withTarget(this, getWorkLoop());
}

bool SR9700Ethernet::configureInterface(IONetworkInterface *interfaceToSet) {
    if (!super::configureInterface(interfaceToSet)) return false;
    IONetworkData *data = interfaceToSet->getParameter(kIONetworkStatsKey);
    stats = data ? const_cast<IONetworkStats *>(static_cast<const IONetworkStats *>(data->getBuffer())) : nullptr;
    return stats != nullptr;
}

// MARK: USB

bool SR9700Ethernet::allocateBuffers() {
    for (auto &b : rx)
        if (!(b.memory = IOBufferMemoryDescriptor::withCapacity(kRxSize, kIODirectionIn))) return false;
    for (auto &b : tx)
        if (!(b.memory = IOBufferMemoryDescriptor::withCapacity(kTxSize, kIODirectionOut))) return false;
    return true;
}

bool SR9700Ethernet::openDevice() {
    if (!device->open(this)) { LOG("device is in use"); return false; }
    deviceOpen = true;
    const ConfigurationDescriptor *config = device->getConfigurationDescriptor(0);
    if (!config || device->setConfiguration(config->bConfigurationValue, false) != kIOReturnSuccess) {
        LOG("could not configure the adapter");
        return false;
    }
    if (OSIterator *children = device->getChildIterator(gIOServicePlane)) {
        while (OSObject *child = children->getNextObject()) {
            if (IOUSBHostInterface *found = OSDynamicCast(IOUSBHostInterface, child)) {
                interface = found;
                interface->retain();
                break;
            }
        }
        children->release();
    }
    if (!interface || !interface->open(this)) { LOG("no usable interface"); return false; }
    interfaceOpen = true;

    const ConfigurationDescriptor *cd = interface->getConfigurationDescriptor();
    const InterfaceDescriptor *id = interface->getInterfaceDescriptor();
    const EndpointDescriptor *ep = nullptr;
    while (cd && id && (ep = getNextEndpointDescriptor(cd, id, reinterpret_cast<const Descriptor *>(ep)))) {
        if (getEndpointType(ep) != kEndpointTypeBulk) continue;
        IOUSBHostPipe *&pipe = getEndpointDirection(ep) == kEndpointDirectionIn ? inPipe : outPipe;
        if (!pipe) pipe = interface->copyPipe(getEndpointAddress(ep));
    }
    if (!inPipe || !outPipe) { LOG("data pipes not found"); return false; }

    writeRegister(kNCR, kNCRReset);
    IOSleep(1);
    if (readRegisters(kPAR, mac.bytes, sizeof(mac.bytes)) != kIOReturnSuccess) { LOG("could not read the address"); return false; }
    static const uint8_t zero[6] = {};
    if ((mac.bytes[0] & 1) || !memcmp(mac.bytes, zero, 6)) { LOG("the adapter has no valid address"); return false; }
    writeRegister(kPRR, kPRRPhyReset);
    IOSleep(20);
    writeRegister(kPRR, 0);
    IOSleep(2);
    return writeReceiveControl(false) == kIOReturnSuccess;
}

void SR9700Ethernet::closeDevice() {
    if (interfaceOpen) { interfaceOpen = false; interface->close(this); }
    if (deviceOpen) { deviceOpen = false; device->close(this); }
}

IOReturn SR9700Ethernet::readRegisters(uint8_t reg, void *data, uint16_t length) {
    DeviceRequest request = { 0xC0, kReadRegisters, 0, reg, length };
    uint32_t done = 0;
    IOReturn rc = device->deviceRequest(this, request, data, done, kRequestTimeoutMS);
    return rc == kIOReturnSuccess && done != length ? kIOReturnUnderrun : rc;
}

IOReturn SR9700Ethernet::writeRegister(uint8_t reg, uint8_t value) {
    DeviceRequest request = { 0x40, kWriteRegister, value, reg, 0 };
    uint32_t done = 0;
    return device->deviceRequest(this, request, static_cast<void *>(nullptr), done, kRequestTimeoutMS);
}

IOReturn SR9700Ethernet::writeReceiveControl(bool enabled) {
    // All multicast is accepted; macOS filters what it doesn't want.
    uint8_t value = kRCRDropCRC | kRCRDropLong | kRCRAllMulticast;
    if (enabled) value |= kRCREnable;
    if (promiscuous) value |= kRCRPromiscuous;
    return writeRegister(kRCR, value);
}

// MARK: Network interface

IOReturn SR9700Ethernet::enable(IONetworkInterface *) {
    if (gone) return kIOReturnNoDevice;
    if (running) return kIOReturnSuccess;
    rxErrors = 0;
    stalled = false;
    running = true;
    IOReturn rc = writeReceiveControl(true);
    for (UInt32 i = 0; rc == kIOReturnSuccess && i < kRxCount; i++) rc = queueRead(i);
    if (rc != kIOReturnSuccess) {
        LOG("could not enable (0x%x)", rc);
        stopTraffic();
        return rc;
    }
    linkUp = false;
    linkSpeed = 0;
    setLinkStatus(kIONetworkLinkValid);
    queue->setCapacity(256);
    queue->start();
    timer->setTimeoutMS(100);
    return kIOReturnSuccess;
}

IOReturn SR9700Ethernet::disable(IONetworkInterface *) {
    timer->cancelTimeout();
    stopTraffic();
    if (!gone) writeReceiveControl(false);
    linkUp = false;
    setLinkStatus(kIONetworkLinkValid);
    return kIOReturnSuccess;
}

void SR9700Ethernet::stopTraffic() {
    running = false;
    if (queue) {
        queue->stop();
        queue->flush();
    }
    // Synchronous: no read or write completes after these return.
    if (inPipe) inPipe->abort(IOUSBHostIOSource::kAbortSynchronous);
    if (outPipe) outPipe->abort(IOUSBHostIOSource::kAbortSynchronous);
}

void SR9700Ethernet::checkLink(IOTimerEventSource *source) {
    if (!running) return;
    uint8_t status = 0;
    if (readRegisters(kNSR, &status, 1) == kIOReturnSuccess) {
        bool up = status & kNSRLink;
        uint32_t speed = up ? ((status & kNSRSpeed10) ? 10 : 100) : 0;
        if (up != linkUp || speed != linkSpeed) {
            linkUp = up;
            linkSpeed = speed;
            if (up) setLinkStatus(kIONetworkLinkValid | kIONetworkLinkActive, speed == 10 ? medium10 : medium100);
            else setLinkStatus(kIONetworkLinkValid);
            LOG("link %s, %u Mbit/s", up ? "up" : "down", speed);
        }
    }
    if (running) source->setTimeoutMS(2000);
}

// MARK: Receive

IOReturn SR9700Ethernet::queueRead(UInt32 index) {
    IOUSBHostCompletion done = { this, readDone, reinterpret_cast<void *>(static_cast<uintptr_t>(index)) };
    return inPipe->io(rx[index].memory, kRxSize, &done);
}

void SR9700Ethernet::readDone(void *owner, void *param, IOReturn status, uint32_t bytes) {
    SR9700Ethernet *me = static_cast<SR9700Ethernet *>(owner);
    UInt32 index = static_cast<UInt32>(reinterpret_cast<uintptr_t>(param));
    if (!me->running || status == kIOReturnAborted || status == kIOReturnNotResponding || status == kIOReturnNoDevice) return;
    if (status == kIOReturnSuccess) {
        me->rxErrors = 0;
        me->parseReceive(static_cast<const uint8_t *>(me->rx[index].memory->getBytesNoCopy()),
                         bytes < kRxSize ? bytes : static_cast<uint32_t>(kRxSize));
    } else {
        if (me->stats) me->stats->inputErrors++;
        if (++me->rxErrors > kMaxReadErrors) {
            LOG("too many receive errors (0x%x); unplug the adapter and plug it back in", status);
            return;
        }
        if (status == kUSBHostReturnPipeStalled) me->inPipe->clearStall(false);
    }
    IOReturn rc = me->queueRead(index);
    if (rc != kIOReturnSuccess && me->running) LOG("could not queue a read (0x%x)", rc);
}

// A transfer holds one or more packets: status, length low, length high, frame, 4-byte CRC.
// The length comes from the adapter, so it is checked against the bytes actually received.
void SR9700Ethernet::parseReceive(const uint8_t *data, uint32_t length) {
    bool queued = false;
    while (length > 7) {
        uint32_t total = data[1] | static_cast<uint32_t>(data[2]) << 8;
        if (data[0] != kReceiveOK || total < 4 + 14 || total > kMaxFrame + 4 || total > length - 3) {
            if (stats) stats->inputErrors++;
            break;
        }
        uint32_t frame = total - 4;
        mbuf_t packet = allocatePacket(frame);
        if (packet) {
            if (mbuf_copyback(packet, 0, frame, data + 3, MBUF_DONTWAIT) == 0) {
                netif->inputPacket(packet, frame, IONetworkInterface::kInputOptionQueuePacket);
                if (stats) stats->inputPackets++;
                queued = true;
            } else {
                freePacket(packet);
                if (stats) stats->inputErrors++;
            }
        } else if (stats) {
            stats->inputErrors++;
        }
        data += total + 3;
        length -= total + 3;
    }
    if (queued) netif->flushInputQueue();
}

// MARK: Send

UInt32 SR9700Ethernet::outputPacket(mbuf_t packet, void *) {
    size_t frame = mbuf_pkthdr_len(packet);
    if (!running || !linkUp || frame == 0 || frame > kMaxFrame) {
        freePacket(packet);
        if (stats) stats->outputErrors++;
        return kIOReturnOutputDropped;
    }
    UInt32 index = 0;
    for (int attempt = 0; attempt < 2; attempt++) {
        for (index = 0; index < kTxCount && !OSCompareAndSwap(0, 1, &tx[index].busy); index++) {}
        if (index < kTxCount) break;
        // Say we are waiting, then look once more in case a write finished meanwhile.
        stalled = true;
        OSSynchronizeIO();
    }
    if (index == kTxCount) return kIOReturnOutputStall;     // the queue keeps the packet

    uint8_t *out = static_cast<uint8_t *>(tx[index].memory->getBytesNoCopy());
    bool copied = mbuf_copydata(packet, 0, frame, out + 2) == 0;
    freePacket(packet);
    IOReturn rc = kIOReturnError;
    if (copied) {
        size_t length = frame;
        if (length < kMinFrame) { bzero(out + 2 + length, kMinFrame - length); length = kMinFrame; }
        // A transfer must not end exactly on a 64-byte USB packet, so add a byte if it would.
        if ((length + 2) % 64 == 0) out[2 + length++] = 0;
        out[0] = length & 0xFF;
        out[1] = (length >> 8) & 0xFF;
        IOUSBHostCompletion done = { this, writeDone, reinterpret_cast<void *>(static_cast<uintptr_t>(index)) };
        rc = outPipe->io(tx[index].memory, static_cast<uint32_t>(length + 2), &done);
    }
    if (rc != kIOReturnSuccess) {
        OSCompareAndSwap(1, 0, &tx[index].busy);
        if (rc == kUSBHostReturnPipeStalled) outPipe->clearStall(true);
        if (stats) stats->outputErrors++;
        return kIOReturnOutputDropped;
    }
    if (stats) stats->outputPackets++;
    return kIOReturnOutputSuccess;
}

void SR9700Ethernet::writeDone(void *owner, void *param, IOReturn status, uint32_t) {
    SR9700Ethernet *me = static_cast<SR9700Ethernet *>(owner);
    UInt32 index = static_cast<UInt32>(reinterpret_cast<uintptr_t>(param));
    OSCompareAndSwap(1, 0, &me->tx[index].busy);
    if (!me->running) return;
    if (status != kIOReturnSuccess && status != kIOReturnAborted) {
        if (me->stats) me->stats->outputErrors++;
        if (status == kUSBHostReturnPipeStalled) me->outPipe->clearStall(false);
    }
    if (me->stalled) {
        me->stalled = false;
        me->queue->service(IOBasicOutputQueue::kServiceAsync);
    }
}

// MARK: Settings

IOReturn SR9700Ethernet::getHardwareAddress(IOEthernetAddress *address) {
    *address = mac;
    return kIOReturnSuccess;
}

IOReturn SR9700Ethernet::setPromiscuousMode(bool active) {
    promiscuous = active;
    return running ? writeReceiveControl(true) : kIOReturnSuccess;
}

IOReturn SR9700Ethernet::setMulticastMode(bool) { return kIOReturnSuccess; }
IOReturn SR9700Ethernet::setMulticastList(IOEthernetAddress *, UInt32) { return kIOReturnSuccess; }
const OSString *SR9700Ethernet::newVendorString() const { return OSString::withCString("CoreChip"); }
const OSString *SR9700Ethernet::newModelString() const { return OSString::withCString("SR9700 USB Ethernet"); }
