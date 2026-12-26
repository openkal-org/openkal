module okc.datagram;

import openkal.version;
import openkal.macros;
import openkal.types;
import openkal.datagram;
import okc.report;
import okc.spec;

namespace okc::datagram {

#ifdef MCPP_FEATURE_DATAGRAM
namespace {

kal_endpoint loopback_v4(kal_u32 port) {
    kal_endpoint ep{};
    ep.addr[0] = 127; ep.addr[1] = 0; ep.addr[2] = 0; ep.addr[3] = 1;
    ep.addr_len = 4;
    ep.port = port;
    return ep;
}

}  // namespace
#endif

void run() {
    heading("openkal.datagram");
#ifndef MCPP_FEATURE_DATAGRAM
    unobserved(kind::behaviour, "openkal.datagram", "the interface was not selected");
    return;
#else
    claim("kal_props(kal::macros::KAL_IFACE_DATAGRAM_M)", kal_props(kal::macros::KAL_IFACE_DATAGRAM_M));

    kal_endpoint want = loopback_v4(0);
    kal_datagram receiver{};
    const int orc = kal_datagram_open(&want, &receiver);
    if (orc != kal_ok) {
        unobserved(kind::behaviour, "openkal.datagram",
                   "a loopback endpoint could not be opened in this environment");
        return;
    }
    observe(kind::behaviour, true, "an endpoint opens on the loopback address");

    kal_endpoint bound{};
    const int brc = kal_datagram_local(receiver, &bound);
    observe(kind::behaviour, brc == kal_ok && bound.port != 0,
            "an endpoint opened on port zero reports the port it was given");
    if (brc != kal_ok || bound.port == 0) { kal::datagram::close(receiver); return; }

    kal_datagram sender{};
    const int src = kal_datagram_open(nullptr, &sender);
    observe(kind::behaviour, src == kal_ok,
            "an endpoint that only sends is opened without a local address");
    if (src != kal_ok) { kal::datagram::close(receiver); return; }

    kal_endpoint to = loopback_v4(bound.port);

    // A MESSAGE IS SENT WHOLE OR NOT AT ALL, which is the property that
    // distinguishes this interface from a stream. The count reported is
    // therefore always the length that was given.
    {
        const char msg[] = "openkal";
        const kal_intptr w = kal_datagram_send_to(sender, msg, sizeof msg - 1, &to);
        observe(kind::behaviour, w == static_cast<kal_intptr>(sizeof msg - 1),
                "a message is sent whole and the count is the length given");

        kal_endpoint from{};
        char buf[16] = {0};
        const kal_intptr r = kal_datagram_recv_from(receiver, buf, sizeof buf, &from);
        bool same = r == static_cast<kal_intptr>(sizeof msg - 1);
        for (kal_intptr i = 0; same && i < r; ++i)
            if (buf[i] != msg[i]) same = false;
        observe(kind::behaviour, same, "the message received is the message sent");
        observe(kind::behaviour, r < 0 || from.addr_len == 4,
                "the sender of a received message is reported");
    }

    // A MESSAGE LONGER THAN THE BUFFER IS TRUNCATED AND THE EXCESS IS LOST,
    // which is what the medium does. What is observed is that the operation
    // reports what it placed in the buffer rather than what was sent, because a
    // caller that trusted the larger number would read beyond its own buffer.
    {
        char big[64];
        for (auto& c : big) c = 'x';
        const kal_intptr w = kal_datagram_send_to(sender, big, sizeof big, &to);
        if (w >= 0) {
            char small[8] = {0};
            kal_endpoint from{};
            const kal_intptr r = kal_datagram_recv_from(receiver, small, sizeof small, &from);
            observe(kind::behaviour, r >= 0 && static_cast<kal_uintptr>(r) <= sizeof small,
                    "a truncated message reports the count placed in the buffer");
        } else {
            unobserved(kind::behaviour, "truncation reports the buffered count",
                       "the larger message could not be sent");
        }
    }

    kal::datagram::close(sender);
    kal::datagram::close(receiver);

    // A MESSAGE TO EVERY HOST OF THE LINK (0.27.7, clause 11, entry 81). An environment without a link refuses one as it
    // refuses any address nothing leads to; what is observed is that nobody refuses it for want of a permission, and
    // that one that was sent comes back to an endpoint of this host as to any other's.
    if (kal::datagram::has(kal::datagram::broadcast)) {
        kal_endpoint any{};
        any.addr_len = 4;
        kal_datagram hears{}, tells{};
        kal_endpoint at{};
        if (kal_datagram_open(&any, &hears) == kal_ok && kal_datagram_local(hears, &at) == kal_ok && kal_datagram_open(nullptr, &tells) == kal_ok) {
            kal_endpoint all{};
            all.addr[0] = all.addr[1] = all.addr[2] = all.addr[3] = 255;
            all.addr_len = 4;
            all.port     = at.port;
            const char msg[] = "openkal to all";
            const kal_intptr w = kal_datagram_send_to(tells, msg, sizeof msg - 1, &all);
            observe(kind::behaviour, w != -kal_err_permission && w != -kal_err_invalid, "a message to every host of the link is not refused for want of a permission (0.27.7)");
            if (w == static_cast<kal_intptr>(sizeof msg - 1)) {
                // One to this endpoint alone follows, so that the wait ends where the link keeps the first to itself.
                kal_endpoint own = loopback_v4(at.port);
                (void)kal_datagram_send_to(tells, "own", 3, &own);
                char buf[32] = {0};
                kal_endpoint from{};
                const kal_intptr r = kal_datagram_recv_from(hears, buf, sizeof buf, &from);
                if (r == w) observe(kind::behaviour, buf[0] == 'o' && buf[8] == 't', "and is received as it was sent (0.27.7)");
                else unobserved(kind::behaviour, "a message to every host is received", "the link did not give it back to this host at once");
            } else {
                unobserved(kind::behaviour, "a message to every host is received", "no link takes one here");
            }
        }
        if (hears.h != 0) kal::datagram::close(hears);
        if (tells.h != 0) kal::datagram::close(tells);
    } else {
        unobserved(kind::behaviour, "a message to every host of the link", "KAL_DGRAM_PROP_BROADCAST is not claimed");
    }

    // An endpoint of a length this implementation does not know is refused
    // rather than read as one it does, for the same reason as in openkal.conn.
    {
        kal_endpoint odd{};
        odd.addr_len = 7;
        odd.port = 9;
        kal_datagram d{};
        const int rc = kal_datagram_open(&odd, &d);
        observe(kind::behaviour, rc == kal_err_invalid,
                "an endpoint of unknown length is refused, not misread");
        if (rc == kal_ok) kal::datagram::close(d);
    }
#endif
}

}
