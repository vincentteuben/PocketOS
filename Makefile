all:
	sh build.sh

null:
	sh build.sh null

waveshare:
	sh build.sh waveshare

acceptance:
	sh build.sh acceptance

performance:
	sh build.sh performance

# Native Tab5 (ESP-IDF 5.5.x)
tab5:
	sh build.sh tab5

tab5-test:
	sh build.sh tab5 test
