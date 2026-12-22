let meta = #{
    name: "hw-vm",
    description: "Laptop VFIO QEMU: score serial or deploy an ELF. Stop with monitor quit, never kill the qemu pid. Does not flash.",
    when_to_use: "When testing GreenJade on the G752VT VFIO VM (rtl8168 passthrough). Score-only by default; deploy=true copies ELF and relaunches.",
    phases: [
        #{ title: "Inventory", detail: "stamp, SSH, qemu, monitor socket, WiFi" },
        #{ title: "Build", detail: "optional: ELF matches stamp (no flash, no stamp bump)" },
        #{ title: "Cycle", detail: "optional: monitor quit, scp ELF, relaunch" },
        #{ title: "Score", detail: "serial keys + ping/SSH probe vs stamp" },
        #{ title: "Honesty", detail: "r8169 link / sshd live / ping / echo != Dual DoD close" },
        #{ title: "Report", detail: "facts; Dual DoD A/B OPEN" },
    ],
};

let inventory_schema = #{
    "type": "object", "required": ["ok", "stamp", "qemu_alive", "monitor_ok", "wifi_ok", "notes"],
    "properties": #{
        "ok": #{ "type": "boolean" },
        "stamp": #{ "type": "string" },
        "qemu_alive": #{ "type": "boolean" },
        "monitor_ok": #{ "type": "boolean" },
        "wifi_ok": #{ "type": "boolean" },
        "notes": #{ "type": "string" },
    },
};
let pack_schema = #{
    "type": "object", "required": ["ok", "stamp", "notes"],
    "properties": #{
        "ok": #{ "type": "boolean" },
        "stamp": #{ "type": "string" },
        "notes": #{ "type": "string" },
    },
};
let cycle_schema = #{
    "type": "object", "required": ["ok", "stopped_how", "launched", "elf_sha", "notes"],
    "properties": #{
        "ok": #{ "type": "boolean" },
        "stopped_how": #{ "type": "string" },
        "launched": #{ "type": "boolean" },
        "elf_sha": #{ "type": "string" },
        "notes": #{ "type": "string" },
    },
};
let score_schema = #{
    "type": "object", "required": ["stamp_match", "nic_live", "linkok", "sshd_live", "ping_ok", "notes"],
    "properties": #{
        "stamp_match": #{ "type": "boolean" },
        "nic_live": #{ "type": "boolean" },
        "linkok": #{ "type": "boolean" },
        "sshd_live": #{ "type": "boolean" },
        "ping_ok": #{ "type": "boolean" },
        "notes": #{ "type": "string" },
    },
};
let findings_schema = #{
    "type": "object", "required": ["findings"],
    "properties": #{
        "findings": #{ "type": "array", "maxItems": 8, "items": #{
            "type": "object", "required": ["file", "issue"],
            "properties": #{
                "file": #{ "type": "string" },
                "issue": #{ "type": "string" },
            },
        }},
    },
};

fn trimmed(s) {
    if type_of(s) == "string" { s.trim(); s } else { "" }
}

fn output_map(r) {
    if r == () { return (); }
    if r.success != true { return (); }
    if r.output == () { return (); }
    if type_of(r.output) != "map" { return (); }
    r.output
}

fn yn(b) {
    if b == true { "yes" } else { "no" }
}

let want_stamp = "";
let host = "tester@10.200.125.214";
let lab_dir = "/home/tester/gj-qemu";
let do_deploy = false;
if args != () {
    if args.stamp != () { want_stamp = trimmed(args.stamp); }
    if args.host != () {
        let h = trimmed(args.host);
        if h != "" { host = h; }
    }
    if args.dir != () {
        let d = trimmed(args.dir);
        if d != "" { lab_dir = d; }
    }
    if args.deploy == true { do_deploy = true; }
}
if args == () {
    pause("verification", "Pass args.stamp (fly bar, e.g. 0.1.263). Optional: host, dir, deploy=true (monitor quit + copy ELF + relaunch). Score-only is default and must not stop a live VM.");
}

phase("Inventory");
let inv_p = "";
inv_p += "You are GreenJade hw-vm. Read AGENTS.md and .grok/agents/hw-vm.md. Use tools.\n";
inv_p += "Do not flash. Do not kill qemu. Do not pkill. Do not netplan apply. Do not USBCMD.RS=1.\n";
inv_p += "SSH host: ";
inv_p += host;
inv_p += "\nLab dir: ";
inv_p += lab_dir;
inv_p += "\n";
if want_stamp != "" {
    inv_p += "Operator expected stamp: ";
    inv_p += want_stamp;
    inv_p += "\n";
}
inv_p += "1. Read kernel/include/gj/config.h GJ_IMAGE_VERSION. Run ./scripts/gj-image-version.sh --report if build/greenjade.elf exists.\n";
inv_p += "2. SSH BatchMode: ip -br addr (wifi wlp2s0 must be UP). ps for qemu-system-x86_64 named gj-vfio-grub. ls -l the monitor unix socket and serial-vfio.log.\n";
inv_p += "3. qemu_alive=true only if that qemu process is running. monitor_ok=true only if monitor-vfio.sock exists as a socket.\n";
inv_p += "4. wifi_ok=true only if wlp2s0 has 10.200.125.214 or the host still answers SSH.\n";
inv_p += "5. stamp = config.h version. ok=true if SSH worked. notes = pid, sock path, serial bytes, stamps. Empty notes only after those checks.\n";
inv_p += "Do not stop the VM in this phase.\n";
let inv = agent(inv_p, #{
    label: "inventory",
    agent_type: "hw-vm",
    capability_mode: "execute",
    output_schema: inventory_schema,
});
let inv_out = output_map(inv);
let stamp = want_stamp;
if inv_out != () && inv_out.stamp != () {
    let got = trimmed(inv_out.stamp);
    if got != "" { stamp = got; }
}
if stamp == "" { stamp = "unknown"; }
let qemu_alive = false;
let monitor_ok = false;
let wifi_ok = false;
if inv_out != () {
    if inv_out.qemu_alive == true { qemu_alive = true; }
    if inv_out.monitor_ok == true { monitor_ok = true; }
    if inv_out.wifi_ok == true { wifi_ok = true; }
}
log("inventory stamp=" + stamp + " qemu=" + yn(qemu_alive) + " monitor=" + yn(monitor_ok) + " wifi=" + yn(wifi_ok));

let build_ok = true;
if do_deploy {
    phase("Build");
    let bp = "";
    bp += "You are GreenJade hwtest-packer. Read AGENTS.md. Use tools. Do not flash. Do not bump GJ_IMAGE_VERSION. Do not edit product sources.\n";
    bp += "Working stamp: ";
    bp += stamp;
    bp += "\nEnsure build/greenjade.elf exists and ./scripts/gj-image-version.sh --report equals that stamp.\n";
    bp += "If the ELF is missing or stamp mismatches, run: make drivers-udx && make. Stop on first hard fail.\n";
    bp += "ok=true only if the ELF report matches stamp ";
    bp += stamp;
    bp += ". notes = sha256 of build/greenjade.elf + build/user/drivers/r8169_udx if present.\n";
    let built = agent(bp, #{
        label: "build-elf",
        agent_type: "hwtest-packer",
        capability_mode: "execute",
        output_schema: pack_schema,
    });
    let bo = output_map(built);
    build_ok = false;
    if bo != () && bo.ok == true { build_ok = true; }
    if build_ok { log("build-elf ok"); } else { log("build-elf not ok"); }
}

let cycle_ok = false;
let stopped_how = "none";
let launched = false;
let elf_sha = "";
if do_deploy {
    phase("Cycle");
    if build_ok == false {
        log("skip cycle: ELF not ready");
    } else {
        await_user("user", "Resume to stop the live VFIO VM via QEMU monitor quit (not kill), copy build/greenjade.elf, and relaunch. WiFi 10.200.125.214 must stay up. Do not flash.");
        let cp = "";
        cp += "You are GreenJade hw-vm. Read AGENTS.md and .grok/agents/hw-vm.md. Use tools.\n";
        cp += "HARD LAW: stop QEMU with the unix monitor HMP command quit. Never kill the qemu pid. Never pkill. Never system_powerdown (hung guest ignores ACPI). Never system_reset (does not rebuild the ISO).\n";
        cp += "If monitor-vfio.sock is missing or quit fails: set ok=false, stopped_how=refused_kill, launched=false. Do not escalate to kill.\n";
        cp += "Never netplan apply. Never dhclient. Never USBCMD.RS=1. Never flash. Never pass xHCI or NVIDIA. Keep x-no-mmap=on. No OVMF.\n";
        cp += "SSH: ";
        cp += host;
        cp += "\nDir: ";
        cp += lab_dir;
        cp += "\nStamp: ";
        cp += stamp;
        cp += "\nSteps:\n";
        cp += "1. If qemu is alive, send quit to ";
        cp += lab_dir;
        cp += "/monitor-vfio.sock (python3 AF_UNIX or socat). Wait until ps has no gj-vfio-grub qemu.\n";
        cp += "2. scp local build/greenjade.elf to ";
        cp += lab_dir;
        cp += "/greenjade.elf.new, sha256 MATCH, mv to greenjade.elf. Copy build/gjblobs.img and build/user/drivers/r8169_udx the same way; the kernel carries no userspace ELF, so run-gj-vfio-grub.sh must put both in the ISO and grub.cfg must have module2 /boot/gjblobs.img gjblobs and module2 /boot/r8169_udx r8169_udx (add if absent and report it).\n";
        cp += "3. Truncate serial-vfio.log. Relaunch root setsid ";
        cp += lab_dir;
        cp += "/run-gj-vfio-grub.sh (rebuilds gj-mb2.iso). sudo -n; do not embed passwords in the tree.\n";
        cp += "4. Confirm new qemu process and monitor socket.\n";
        cp += "stopped_how must be quit if you stopped it, none if it was already down, refused_kill if you refused to kill.\n";
        cp += "ok=true only if the new guest is running with the copied ELF. elf_sha = sha256 hex. notes = facts.\n";
        let cyc = agent(cp, #{
            label: "cycle",
            agent_type: "hw-vm",
            capability_mode: "execute",
            output_schema: cycle_schema,
        });
        let co = output_map(cyc);
        if co != () {
            if co.ok == true { cycle_ok = true; }
            if co.launched == true { launched = true; }
            if co.stopped_how != () { stopped_how = trimmed(co.stopped_how); }
            if co.elf_sha != () { elf_sha = trimmed(co.elf_sha); }
        }
        log("cycle ok=" + yn(cycle_ok) + " stopped_how=" + stopped_how);
    }
} else {
    log("deploy=false (score-only; live VM not stopped)");
}

phase("Score");
let sp = "";
sp += "You are GreenJade hw-vm. Read AGENTS.md and .grok/agents/hw-vm.md. Use tools.\n";
sp += "Do not flash. Do not kill qemu. Do not USBCMD.RS=1.\n";
sp += "SSH: ";
sp += host;
sp += "\nSerial: ";
sp += lab_dir;
sp += "/serial-vfio.log\nNamed stamp: ";
sp += stamp;
sp += "\nGrep the serial (use grep/read via ssh). Set booleans from THIS boot's log:\n";
sp += "- stamp_match: line main: image version= equals ";
sp += stamp;
sp += "\n- nic_live: userspace r8169_udx host started under slot tag rtl8168_udx (not retired in-tree ChipCmd hop)\n";
sp += "- linkok: r8169 phy link=1 (or link up) present on this boot\n";
sp += "- sshd_live: sshd: live / Server listening (entry=0x4000000)\n";
sp += "- ping_ok: host ping -c 2 10.200.125.50 succeeded when linkok is true\n";
sp += "If ping_ok is true, report any bounded SSH probe facts in notes (interactive ssh -t is the Dual DoD B close bar; banner, key refusal, or single echo are not close).\n";
sp += "notes = grepped lines (truncate). Empty notes only after the greps. Dual DoD B OPEN.\n";
let scored = agent(sp, #{
    label: "score-serial",
    agent_type: "hw-vm",
    capability_mode: "execute",
    output_schema: score_schema,
});
let so = output_map(scored);
let stamp_match = false;
let nic_live = false;
let linkok = false;
let sshd_live = false;
let ping_ok = false;
let score_notes = "";
if so != () {
    if so.stamp_match == true { stamp_match = true; }
    if so.nic_live == true { nic_live = true; }
    if so.linkok == true { linkok = true; }
    if so.sshd_live == true { sshd_live = true; }
    if so.ping_ok == true { ping_ok = true; }
    if so.notes != () { score_notes = trimmed(so.notes); }
}
log("score stamp_match=" + yn(stamp_match) + " nic_live=" + yn(nic_live) + " linkok=" + yn(linkok) + " ping_ok=" + yn(ping_ok));

phase("Honesty");
let hp = "";
hp += "You are GreenJade honesty-auditor (fail-closed, no-densify). Read-only tools.\n";
hp += "Read AGENTS.md. Stamp under review: ";
hp += stamp;
hp += "\nThis run is a laptop VFIO VM, not a DUT flash unless notes say extracted ESP.\n";
hp += "Score booleans from the sibling (untrusted until you treat them as claims, not close): stamp_match=";
hp += yn(stamp_match);
hp += " nic_live=";
hp += yn(nic_live);
hp += " linkok=";
hp += yn(linkok);
hp += " sshd_live=";
hp += yn(sshd_live);
hp += " ping_ok=";
hp += yn(ping_ok);
hp += "\nEmit at most 8 {file, issue} over-claims if docs or this run would close Dual DoD A/B, call link/ping/banner/echo login, or invent 0.2.0.\n";
hp += "Empty list only after reading AGENTS.md Dual DoD rows. Do not edit. Do not densify.\n";
let hon = agent(hp, #{
    label: "honesty",
    agent_type: "honesty-auditor",
    capability_mode: "read-only",
    output_schema: findings_schema,
});
let findings = [];
let ho = output_map(hon);
if ho != () && ho.findings != () {
    for f in ho.findings { findings.push(f); }
}
log(findings.len().to_string() + " honesty findings");

phase("Report");
let report = "";
report += "# hw-vm\n\n";
report += "- stamp: ";
report += stamp;
report += "\n- host: ";
report += host;
report += "\n- dir: ";
report += lab_dir;
report += "\n- deploy: ";
report += yn(do_deploy);
report += "\n- qemu_alive (inventory): ";
report += yn(qemu_alive);
report += "\n- monitor_ok: ";
report += yn(monitor_ok);
report += "\n- wifi_ok: ";
report += yn(wifi_ok);
if do_deploy {
    report += "\n- build_ok: ";
    report += yn(build_ok);
    report += "\n- cycle_ok: ";
    report += yn(cycle_ok);
    report += "\n- stopped_how: ";
    report += stopped_how;
    report += " (must be quit, never kill)\n- launched: ";
    report += yn(launched);
    report += "\n- elf_sha: ";
    report += elf_sha;
}
report += "\n- stamp_match: ";
report += yn(stamp_match);
report += "\n- nic_live: ";
report += yn(nic_live);
report += "\n- linkok: ";
report += yn(linkok);
report += "\n- sshd_live: ";
report += yn(sshd_live);
report += "\n- ping_ok: ";
report += yn(ping_ok);
report += "\n- honesty findings: ";
report += findings.len().to_string();
report += "\n- Dual DoD A/B: OPEN (r8169 link / sshd live / ping / banner / echo != interactive login)\n";
report += "- stop law: QEMU monitor quit; never kill pid; never pkill -f; never system_powerdown as the stop\n";
report += "- flash: human only\n";
if score_notes != "" {
    report += "\n## Serial notes\n\n";
    report += score_notes;
    report += "\n";
}
if findings.len() > 0 {
    report += "\n## Honesty findings\n";
    for f in findings {
        let fp = "";
        let iss = "";
        if f.file != () { fp = trimmed(f.file); }
        if f.issue != () { iss = trimmed(f.issue); }
        report += "- `";
        report += fp;
        report += "`: ";
        report += iss;
        report += "\n";
    }
}
let path = write_scratch_file("report.md", report);
complete(#{
    path: path,
    stamp: stamp,
    deploy: do_deploy,
    stamp_match: stamp_match,
    nic_live: nic_live,
    linkok: linkok,
    sshd_live: sshd_live,
    ping_ok: ping_ok,
    stopped_how: stopped_how,
    dual_dod_b: "OPEN",
    summary: report,
});
