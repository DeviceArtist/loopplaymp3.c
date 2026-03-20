# Compile and install libmpg123
wget https://downloads.sourceforge.net/project/mpg123/mpg123/1.32.6/mpg123-1.32.6.tar.bz2 
tar xjf mpg123-1.32.6.tar.bz2
cd mpg123-1.32.6
./configure --prefix=/usr
make
sudo make install

# Compile and install libao
wget https://downloads.xiph.org/releases/ao/libao-1.2.0.tar.gz 
tar xzf libao-1.2.0.tar.gz
cd libao-1.2.0
./configure --prefix=/usr
make
sudo make install