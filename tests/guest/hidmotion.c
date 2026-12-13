// SPDX-License-Identifier: GPL-3.0-or-later

// The motion sensors' events as the firmware makes them: their type numbers and the bytes
// of their data (what ikernel puts in a sensor's event queue), and those bytes read back
// through the path the event system reads a queue with. Also the events of the services of
// device motion and orientation, and of a touch, as kernel/iokit.cpp lays them out, read back
// the way locationd and backboardd read them. An entry of several events, and a digitizer's
// numbers, are laid out one way for iOS 18 (Darwin 24) and another for iOS 27.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>

typedef struct __IOHIDEvent* IOHIDEventRef;
IOHIDEventRef IOHIDEventCreateAccelerometerEvent(CFAllocatorRef, uint64_t, double, double, double, uint32_t);
IOHIDEventRef IOHIDEventCreateGyroEvent(CFAllocatorRef, uint64_t, double, double, double, uint32_t);
IOHIDEventRef IOHIDEventCreateCompassEvent(CFAllocatorRef, uint64_t, double, double, double, uint32_t);
IOHIDEventRef IOHIDEventCreateWithBytesInternal(CFAllocatorRef, const uint8_t*, CFIndex);
CFDataRef IOHIDEventCreateData(CFAllocatorRef, IOHIDEventRef);
uint32_t IOHIDEventGetType(IOHIDEventRef);
double IOHIDEventGetFloatValue(IOHIDEventRef, uint32_t);
uint64_t IOHIDEventGetTimeStamp(IOHIDEventRef);
CFIndex IOHIDEventGetIntegerValue(IOHIDEventRef, uint32_t);
const uint8_t* IOHIDEventGetDataValue(IOHIDEventRef, uint32_t);
CFArrayRef IOHIDEventGetChildren(IOHIDEventRef);

struct Header {  // the queue's, before each event
  uint64_t timestamp, sender;
  uint32_t options, attribute_length, event_count;
} __attribute__((packed));

struct Vendor {  // a vendor-defined event's data, before its payload
  uint32_t size, type, options;
  uint8_t depth, reserved[3];
  uint16_t usage_page, usage;
  uint32_t version, length;
} __attribute__((packed));

typedef IOHIDEventRef (*Make)(CFAllocatorRef, uint64_t, double, double, double, uint32_t);

static int check(const char* name, Make make) {
  IOHIDEventRef e = make(NULL, 1234, 0.25, -0.5, -1.0, 0);
  const uint32_t type = IOHIDEventGetType(e);
  CFDataRef d = IOHIDEventCreateData(NULL, e);
  const uint8_t* b = CFDataGetBytePtr(d);
  printf("%s: type %u, %ld bytes:", name, type, CFDataGetLength(d));
  for (CFIndex i = 0; i < CFDataGetLength(d); ++i) printf("%s%02x", i % 4 ? "" : " ", b[i]);
  printf("\n");

  // What ikernel enqueues: the queue's 28-byte header, then the event's data as laid out
  // here (size, type, options, depth; x, y, z in 16.16; motion type, subtype, sequence).
  struct {
    uint64_t timestamp, sender;
    uint32_t options, attribute_length, event_count;
    uint32_t size, type, options2;
    uint8_t depth, reserved[3];
    int32_t x, y, z;
    uint32_t motion_type, motion_subtype, sequence;
  } __attribute__((packed)) q;
  memset(&q, 0, sizeof q);
  q.timestamp = 5678;
  q.event_count = 1;
  q.size = 40;
  q.type = type;
  q.x = 0x4000;    // 0.25
  q.y = -0x8000;   // -0.5
  q.z = -0x10000;  // -1
  q.sequence = 7;
  IOHIDEventRef r = IOHIDEventCreateWithBytesInternal(NULL, (const uint8_t*)&q, sizeof q);
  if (!r) {
    printf("%s: queue bytes: no event\n", name);
    return 1;
  }
  const uint32_t f = type << 16;
  const double x = IOHIDEventGetFloatValue(r, f), y = IOHIDEventGetFloatValue(r, f | 1),
               z = IOHIDEventGetFloatValue(r, f | 2);
  printf("%s: queue bytes: type %u time %llu x %.3f y %.3f z %.3f\n", name, IOHIDEventGetType(r),
         (unsigned long long)IOHIDEventGetTimeStamp(r), x, y, z);
  return IOHIDEventGetType(r) != type || x != 0.25 || y != -0.5 || z != -1.0;
}

// Which way up: an orientation event (type 10) whose orientation type 1 makes its first word
// the device orientation usage (100 + UIDeviceOrientation), with a child carrying the time of
// the sample (vendor-defined, page 0xFF15 usage 2, a u64).
static int orientation(int darwin24) {
  struct {
    struct Header h;
    uint32_t size, type, options;
    uint8_t depth, reserved[3];
    uint32_t usage, unused[3], orientation_type;
    struct Header child_h;
    struct Vendor child;
    uint64_t time;
  } __attribute__((packed)) q;
  memset(&q, 0, sizeof q);
  q.h.timestamp = 5678;
  q.h.event_count = 2;
  q.size = 36;
  q.type = 10;
  q.usage = 103;
  q.orientation_type = 1;
  q.child_h = q.h;
  q.child_h.event_count = 1;
  q.child.size = sizeof q.child + sizeof q.time;
  q.child.type = 1;
  q.child.depth = 1;
  q.child.usage_page = 0xFF15;
  q.child.usage = 2;
  q.child.length = sizeof q.time;
  q.time = 0x123456789;
  size_t size = sizeof q;
  if (darwin24) {  // the child has no header of its own
    memmove(&q.child_h, &q.child, sizeof q.child + sizeof q.time);
    size -= sizeof q.child_h;
  }
  IOHIDEventRef r = IOHIDEventCreateWithBytesInternal(NULL, (const uint8_t*)&q, (CFIndex)size);
  if (!r) {
    printf("orientation: no event\n");
    return 1;
  }
  CFArrayRef children = IOHIDEventGetChildren(r);
  IOHIDEventRef c = children && CFArrayGetCount(children) ? (IOHIDEventRef)CFArrayGetValueAtIndex(children, 0) : NULL;
  const uint8_t* time = c && IOHIDEventGetIntegerValue(c, 0x10003) == 8 ? IOHIDEventGetDataValue(c, 0x10004) : NULL;
  uint64_t t = 0;
  if (time) memcpy(&t, time, 8);
  printf("orientation: type %u usage %ld, child page %lx usage %ld time %llx\n", IOHIDEventGetType(r),
         (long)IOHIDEventGetIntegerValue(r, 0xA0004), c ? (long)IOHIDEventGetIntegerValue(c, 0x10000) : -1L,
         c ? (long)IOHIDEventGetIntegerValue(c, 0x10001) : -1L, (unsigned long long)t);
  return IOHIDEventGetType(r) != 10 || IOHIDEventGetIntegerValue(r, 0xA0004) != 103 || !c ||
         IOHIDEventGetIntegerValue(c, 0x10000) != 0xFF15 || IOHIDEventGetIntegerValue(c, 0x10001) != 2 || t != 0x123456789;
}

// Device motion: a vendor-defined event of Apple's motion page, usage 5, with CoreMotion's
// 60-byte report (version 3 first).
static int device_motion(void) {
  struct {
    struct Header h;
    struct Vendor e;
    uint8_t report[60];
  } __attribute__((packed)) q;
  memset(&q, 0, sizeof q);
  q.h.timestamp = 5678;
  q.h.options = 1;
  q.h.event_count = 1;
  q.e.size = sizeof q.e + sizeof q.report;
  q.e.type = 1;
  q.e.options = 1;
  q.e.usage_page = 0xFF0C;
  q.e.usage = 5;
  q.e.length = sizeof q.report;
  q.report[0] = 3;
  IOHIDEventRef r = IOHIDEventCreateWithBytesInternal(NULL, (const uint8_t*)&q, sizeof q);
  if (!r) {
    printf("device motion: no event\n");
    return 1;
  }
  const uint8_t* report = IOHIDEventGetDataValue(r, 0x10004);
  printf("device motion: type %u page %lx usage %ld length %ld version %d\n", IOHIDEventGetType(r),
         (long)IOHIDEventGetIntegerValue(r, 0x10000), (long)IOHIDEventGetIntegerValue(r, 0x10001),
         (long)IOHIDEventGetIntegerValue(r, 0x10003), report ? report[0] : -1);
  return IOHIDEventGetType(r) != 1 || IOHIDEventGetIntegerValue(r, 0x10000) != 0xFF0C ||
         IOHIDEventGetIntegerValue(r, 0x10001) != 5 || IOHIDEventGetIntegerValue(r, 0x10003) != 60 || !report || report[0] != 3;
}

// A touch: the hand (type 11, transducer 3) and a finger in it (transducer 2), down at a point.
static uint8_t* put(uint8_t* to, const void* data, size_t size) {
  memcpy(to, data, size);
  return to + size;
}

static uint8_t* put_number(uint8_t* to, double v, int darwin24) {
  const int32_t fixed = (int32_t)(v * 65536.0);
  return darwin24 ? put(to, &fixed, sizeof fixed) : put(to, &v, sizeof v);
}

static uint8_t* put_digitizer(uint8_t* to, uint32_t transducer, double x, double y, int darwin24) {
  const uint32_t zero = 0, options = 0x30001 /* absolute, range, touch */ | (transducer == 3 ? 0x80000 : 0);
  const uint32_t head[4] = {darwin24 ? 104 : 160, 11, options, transducer == 2 /* depth */};
  const uint32_t who[6] = {transducer == 2, transducer, transducer == 2 ? 2 : 0, 3, 3, 0};
  const uint32_t quality = 2, generation[4] = {0};
  to = put(to, head, sizeof head);
  to = put_number(to, x, darwin24);
  to = put_number(to, y, darwin24);
  to = put_number(to, 0, darwin24);
  to = put(to, who, sizeof who);
  for (int i = 0; i < 3; ++i) to = put_number(to, 0, darwin24);  // pressures, twist
  to = put(to, &quality, 4);
  if (!darwin24) to = put(to, &zero, 4);
  for (int i = 0; i < 6; ++i) to = put_number(to, i < 3 ? 1 : 5, darwin24);
  return put(to, generation, darwin24 ? 12 : 16);
}

static int touch(int darwin24) {
  uint8_t q[400];
  const struct Header h = {.timestamp = 5678, .options = 0x30001, .event_count = 2};
  uint8_t* end = put(q, &h, sizeof h);
  end = put_digitizer(end, 3, 0.5, 0.25, darwin24);
  if (!darwin24) end = put(end, &h, sizeof h);
  end = put_digitizer(end, 2, 0.5, 0.25, darwin24);
  IOHIDEventRef r = IOHIDEventCreateWithBytesInternal(NULL, q, end - q);
  if (!r) {
    printf("touch: no event\n");
    return 1;
  }
  CFArrayRef children = IOHIDEventGetChildren(r);
  IOHIDEventRef f = children && CFArrayGetCount(children) == 1 ? (IOHIDEventRef)CFArrayGetValueAtIndex(children, 0) : NULL;
  // The fields: x, y, the transducer's type, range, touch, whether it is the display's.
  const double x = f ? IOHIDEventGetFloatValue(f, 0xB0000) : -1, y = f ? IOHIDEventGetFloatValue(f, 0xB0001) : -1;
  const long kind = f ? (long)IOHIDEventGetIntegerValue(f, 0xB0004) : -1;
  const long range = f ? (long)IOHIDEventGetIntegerValue(f, 0xB0008) : -1, down = f ? (long)IOHIDEventGetIntegerValue(f, 0xB0009) : -1;
  const double radius = f ? IOHIDEventGetFloatValue(f, 0xB0014) : -1;
  const long display = (long)IOHIDEventGetIntegerValue(r, 0xB0019);
  printf("touch: type %u, the display's %ld; finger: transducer %ld at %.3f %.3f, range %ld touch %ld, radius %.1f\n",
         IOHIDEventGetType(r), display, kind, x, y, range, down, radius);
  return IOHIDEventGetType(r) != 11 || display != 1 || x != 0.5 || y != 0.25 || kind != 2 || range != 1 || down != 1 || radius != 5.0;
}

int main(void) {
  char release[32] = "";
  size_t size = sizeof release - 1;
  sysctlbyname("kern.osrelease", release, &size, NULL, 0);
  const int darwin24 = atoi(release) <= 24;
  int bad = check("accelerometer", IOHIDEventCreateAccelerometerEvent);
  bad |= check("gyro", IOHIDEventCreateGyroEvent);
  bad |= check("compass", IOHIDEventCreateCompassEvent);
  bad |= orientation(darwin24);
  bad |= device_motion();
  bad |= touch(darwin24);
  if (!bad) printf("done\n");
  return bad;
}
