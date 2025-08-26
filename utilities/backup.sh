SVNROOT=/mnt/bpone/projects/svn
BACKUPROOT=~/local/gumstix/backup/`date +%d%b%Y-%R`
echo ==========================================================================================
echo [Backing up to $BACKUPROOT]
mkdir $BACKUPROOT
echo 
echo [Backing up subversion repository $SVNROOT]
tar -czf $BACKUPROOT/svn.tar.gz $SVNROOT
echo 
echo [Backing up docs $DOCROOT]
cp /mnt/bpone/jason/school/thesis/doc/*.odt $BACKUPROOT/.
cp /mnt/bpone/jason/school/thesis/doc/*.xls $BACKUPROOT/.
cp /mnt/bpone/jason/school/thesis/doc/*.pdf $BACKUPROOT/.
cp /mnt/bpone/jason/school/thesis/doc/*.odg $BACKUPROOT/.
cp /mnt/bpone/jason/school/thesis/doc/*.ppt $BACKUPROOT/.
echo 
echo [Done]
echo 
