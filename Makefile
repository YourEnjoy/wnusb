.PHONY: test build verify-upstream
test:
	go vet ./...
	go test ./...

build:
	GOOS=windows GOARCH=amd64 go build -trimpath -ldflags "-s -w" -o dist/wnusb-windows-amd64.exe ./cmd/wnusb
	GOOS=windows GOARCH=arm64 go build -trimpath -ldflags "-s -w" -o dist/wnusb-windows-arm64.exe ./cmd/wnusb

verify-upstream:
	scripts/verify-upstream-cli.sh
