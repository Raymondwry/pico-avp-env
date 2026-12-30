set -eu
export JAVA_HOME=$PWD/../sdk/amazon-corretto-17.jdk/Contents/Home
export PATH=$JAVA_HOME/bin:$PWD/../sdk/android-15:$PATH
android=$PWD/../sdk/android-35/android.jar
javac --release 8 -classpath "$android" -d classes *.java
d8 --lib "$android" --min-api 29 --output . classes/local/pico/horizon/*.class
