// SPDX-License-Identifier: GPL-3.0-or-later

package main

import (
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"

	"github.com/blacktop/go-plist"
)

// The device ikernel answers as (kernel/identity.h), where the root's firmware is not the
// phone's: the device tree's model, board and target type, the system version of the root,
// and the panel. A phone's root has no such file, and ikernel answers as it always has.
const identityFile = "identity"

const phoneModel = "iPhone14,7"

// The built-in panels, in pixels and pixels an inch, by model (Apple's published sizes).
var panels = map[string][3]int{
	"Watch7,1": {352, 430, 326}, "Watch7,3": {352, 430, 326}, // Series 9, 41 mm
	"Watch7,2": {396, 484, 326}, "Watch7,4": {396, 484, 326}, // Series 9, 45 mm
	"Watch7,5":       {410, 502, 338},   // Ultra 2
	"MacBookAir10,1": {2560, 1600, 227}, // MacBook Air 13" M1
	// iPad mini (6th generation)
	"iPad14,1": {1488, 2266, 326}, "iPad14,2": {1488, 2266, 326},
	"iPhone11,2": {1125, 2436, 458}, // iPhone XS
	"iPhone11,6": {1242, 2688, 458}, // iPhone XS Max
}

// What `uname -v` says on a build, up to the SoC: the kernelcache has it, and no image that
// install unpacks does. A build that is not here keeps the string ikernel has of its own.
var kernels = map[string]string{
	"22H355": "Darwin Kernel Version 24.6.0: Wed Apr 29 20:45:33 PDT 2026; root:xnu-11417.140.69.706.24~1",
}

// hw.cpufamily by SoC (CPUFAMILY_ARM_* of mach/machine.h), where it is not the phone's.
var cpuFamilies = map[uint32]uint32{
	0x8020: 0x07d34b9f, // A12: VORTEX_TEMPEST
}

// socID is the SoC the tree is for, which names it in arm-io's compatible ("arm-io,t8020"):
// what iBoot puts in chip-id, a placeholder in the firmware's tree. 0 where there is none.
func socID(dt *dtNode) uint32 {
	for _, c := range dt.children {
		if n, _ := c.prop("name"); cstr(n) != "arm-io" {
			continue
		}
		v, _ := c.prop("compatible")
		id, err := strconv.ParseUint(strings.TrimPrefix(cstr(v), "arm-io,t"), 16, 32)
		if err == nil {
			return uint32(id)
		}
	}
	return 0
}

// systemVersion is the version and the build of the root that dir is the registry's of;
// empty for a directory with nothing else in it.
func systemVersion(dir string) (version, build string) {
	var sv struct {
		ProductVersion      string
		ProductBuildVersion string
	}
	b, err := os.ReadFile(filepath.Join(dir, "../../../..", "System/Library/CoreServices/SystemVersion.plist"))
	if err != nil {
		return "", ""
	}
	if _, err := plist.Unmarshal(b, &sv); err != nil {
		return "", ""
	}
	return sv.ProductVersion, sv.ProductBuildVersion
}

// writeIdentity writes or removes the identity beside the registry in dir, which is
// System/Library/Caches/idroid of a root (or of a directory with nothing else in it).
func writeIdentity(dir string, dt *dtNode) error {
	path := filepath.Join(dir, identityFile)
	m, _ := dt.prop("model")
	model := cstr(m)
	if model == "" || model == phoneModel {
		if err := os.Remove(path); err != nil && !os.IsNotExist(err) {
			return err
		}
		return nil
	}
	c, _ := dt.prop("compatible")
	t, _ := dt.prop("target-type")
	lines := []string{"machine=" + model, "board=" + cstr(c), "target_type=" + cstr(t)}
	if strings.HasPrefix(model, "Watch") {
		lines = append(lines, "hostname=Apple-Watch")
	} else if strings.HasPrefix(model, "Mac") {
		lines = append(lines, "hostname=Mac")
	}
	if strings.HasPrefix(model, "iPad") {
		lines = append(lines, "hostname=iPad")
	}
	soc := socID(dt)
	if version, build := systemVersion(dir); version != "" {
		lines = append(lines, "os_version="+version, "os_build="+build)
		if k, ok := kernels[build]; ok {
			lines = append(lines, fmt.Sprintf("kern_version=%s/RELEASE_ARM64_T%04X", k, soc))
		}
	}
	if f, ok := cpuFamilies[soc]; ok {
		lines = append(lines, fmt.Sprintf("cpu_family=%#x", f))
	}
	if p, ok := panels[model]; ok {
		lines = append(lines, fmt.Sprintf("panel_width=%d", p[0]), fmt.Sprintf("panel_height=%d", p[1]),
			fmt.Sprintf("panel_ppi=%d", p[2]))
	}
	return writeFileAtomic(path, []byte(strings.Join(lines, "\n")+"\n"))
}
