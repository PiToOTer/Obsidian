//go:build !windows

package core

func isLocked(error) bool { return false }
