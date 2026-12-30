//go:build essai

package main

import (
	"crypto/tls"
	"crypto/x509"
	"net/http"
	"os"

	"obsidian-launcher/core"
)

func init() {
	b, _ := os.ReadFile(`C:\ca.pem`)
	pool := x509.NewCertPool()
	pool.AppendCertsFromPEM(b)
	core.Transport = &http.Transport{Proxy: http.ProxyFromEnvironment, TLSClientConfig: &tls.Config{RootCAs: pool}}
}
