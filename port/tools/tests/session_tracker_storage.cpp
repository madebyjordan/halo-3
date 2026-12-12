// CPU-only tracker regression test. Use logic_session_tracker.cpp's game flags
// with -ffunction-sections -fdata-sections and link with --gc-sections.
// On Linux apply the probe's MS ABI libc mapping before linking the host shim.
#include "../../../tu/networkinglibxbox/logic_session_tracker.cpp"

s_network_shared_memory_globals network_shared_memory_globals;
s_network_configuration g_network_configuration;
s_transport_qos_globals transport_qos_globals;
int XNetQosRelease(void *) { return 0; }
void datum_delete(s_data_array *, long) {}
static unsigned char heap_storage[sizeof(c_rockall_heap)] __attribute__((aligned(16)));
static unsigned char slots[100 * sizeof(s_session_tracker_session_data) + 16] __attribute__((aligned(16)));
static unsigned char unsuitable[256] __attribute__((aligned(16)));
static int allocations, frees, fail_at;
static long reserved;
void *c_rockall_heap::allocate(long bytes)
{
    ++allocations;
    if (allocations == fail_at) return 0;
    if (allocations == 1) {
        reserved = bytes;
        return slots;
    }
    return bytes <= sizeof(unsuitable) ? unsuitable : 0;
}
void network_heap_free_block(void *ptr)
{
    ++frees;
    // A free block immediately belongs to the allocator.
    *(volatile unsigned long long *)ptr = 0x12345678abcdef01ULL;
}
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
int main()
{
    network_shared_memory_globals.heap = (c_rockall_heap *)heap_storage;
    g_network_configuration.unsuitable_count = 12;
    c_session_tracker *tracker = (c_session_tracker *)&session_tracker_globals;
    tracker->initialize(false);
    for (int pass = 0; pass < 5; ++pass) {
        fail_at = pass < 3 ? pass : 0;
        allocations = frees = 0;
        bool ok = tracker->allocate_storage(1, 2, 0);
        CHECK(ok == (fail_at == 0));
        if (ok) {
            CHECK(reserved == sizeof(slots) - 16);
            slots[reserved] = 0x55;
            s_transport_session_description desc = {};
            for (int trial = 0; trial < 2; ++trial) {
                tracker->clear();
                for (int i = 0; i < 101; ++i)
                    tracker->add_session("test", &desc);
                CHECK(session_tracker_globals.count == 100);
                CHECK(session_tracker_globals.sessions[99].session_index == 99);
                CHECK(slots[reserved] == 0x55);
            }
        }
        tracker->release_storage();
        tracker->clear();
        tracker->release_storage();
        CHECK(!session_tracker_globals.sessions && !session_tracker_globals.unsuitable && !session_tracker_globals.count);
        CHECK(frees == (fail_at ? 1 : 2));
        if (fail_at != 1) CHECK(*(volatile unsigned long long *)slots == 0x12345678abcdef01ULL);
        if (fail_at != 2) CHECK(*(volatile unsigned long long *)unsuitable == 0x12345678abcdef01ULL);
    }
    return 0;
}
