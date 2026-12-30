package core

import (
	"errors"
	"syscall"
)

func isLocked(e error) bool {
	return errors.Is(e, syscall.Errno(32)) || errors.Is(e, syscall.Errno(33))
}
